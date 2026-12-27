// cGZWWWSystem, its operation record and NetworkFileCacheBuffer. The original's side is the original's constructor,
// vtables and code; ours is tested twice, through our compiler's vtables and through the image's four vtables with our
// hook rows in them (Route).
//
// No network: gz_www_system_fakes.h. The constructors of three parts, NetworkFileCache (0x97b24b), cRZCookieManager
// (0x974ad4) and cRZFTPClient (0x99477f), are stood in for on both sides: each builds a test class in the memory it is
// given (which is all those constructors receive) that logs its calls and answers from the script. The parts have their
// own tests: gz_www_system_cache.cpp, gz_www_system_cookies.cpp and gz_www_system_client.cpp. The HTTP client is the
// side's own, and WWWSystem_AllTogether runs the system with all four real parts.
//
// Narrowings:
//  - 0x974989 leaves the operation's plain members as they were (it makes the two texts, 0x974990 and 0x97499a ...
//    0x9749ac, and returns), ours clears them: only the texts are compared there, and in the messages only the
//    members the flow sets (RequestId and Client for operations a client has, Transaction for those it finished).
//  - The delivery mode is 0 ... 4 (cGZWWWDelivery), what the callers pass: Request compares it with 4 (0x976e76) and
//    has GuessMode make it 3 or 1 (0x976cec, 0x976d5a), the rest compares it with 0 ... 3 (0x9773bc, 0x975ff7,
//    0x97613d).
//  - An active operation of the kind kFile is not made: LoadFile finishes before it returns, so Cancel (0x975bb7)
//    never meets one; it knows the kinds 1, 2 and 3 only (0x975be7 ... 0x975bf2).
//  - 0x97631f (OnHTTPProgress) gets no null transaction: it reads the transaction's id unchecked (0x976350), and the
//    worker always sends one.
//  - Times that come from the clock are compared as "now" within 30 seconds: an operation's start (RequestHTTP,
//    0x977325, reads the clock at 0x977339, LoadFile, 0x97712d, at 0x9771ba) and the expiry CacheResponse (0x97542b)
//    gives a response without a date, three days (0x975570) from the time it reads at 0x975501. In
//    WWWSystem_AllTogether the names of the cache's files, which are times (0x97bc49 reads the clock at 0x97bc5b),
//    are compared in hundreds of seconds from now.
//  - The adjustor thunks 0x976db5, 0x978596 and 0x974f5b are run in the image's tables; they are not hooked.
#include "gz_www_system_fakes.h"
#include "ts_services_fixture.h"

#include "gz/cGZWWWSystem.h"
#include "rz/cRZMessage2Standard.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iterator>
#include <new>
#include <optional>
#include <string>

namespace {

using namespace wwwfx;

const vtpair::Entry kVtPairs[] = {
    {"cGZWWWSystem+0", cGZWWWSystem::kVTable, &cGZWWWSystem::OwnVTable},
    {"cGZWWWSystem+4", cGZWWWSystem::kWWWVTable, &cGZWWWSystem::OwnWWWVTable},
    {"cGZWWWSystem+8", cGZWWWSystem::kServiceVTable, &cGZWWWSystem::OwnServiceVTable},
    {"cGZWWWSystem+12", cGZWWWSystem::kUnknownVTable, &cGZWWWSystem::OwnUnknownVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// What the parts answer.
struct Script {
    bool contains = false;
    uint32_t cachedSize = 0;
    bool readData = true;
    std::string cachedData = "the cached data";
    bool getFileName = true;
    std::string cachedFile = "C:\\cache\\a cached file.htm";
    bool makeFileName = true;
    std::string madeFile;
    bool store = true;
    bool cookie = false;
};
Script gScript;

std::string TimeText(uint32_t time)
{
    const auto age = static_cast<int32_t>(static_cast<uint32_t>(_time64(nullptr)) - time);
    if (age >= 0 && age < 30) return "now";
    if (age <= -3 * 86400 + 30 && age > -3 * 86400 - 30) return "three days from now";
    return std::to_string(time);
}

class FakeCache : public NetworkFileCache {
public:
    bool Init() override { return Say("Init"); }
    bool Shutdown() override { return Say("Shutdown"); }
    uint32_t AddRef() override
    {
        Say("AddRef");
        return ++mRefCount;
    }
    uint32_t Release() override
    {
        Say("Release");
        if (--mRefCount != 0) return mRefCount;
        delete this;
        return 0;
    }
    bool GetDirectory(cRZString *directory) override
    {
        directory->mString = "C:\\the cache's directory\\";
        return Say("GetDirectory");
    }
    bool SetDirectory(const cRZString *directory) override
    {
        gSide->Text("cache.SetDirectory", *directory);
        return gScript.store;
    }
    bool Contains(const cRZString *url) override
    {
        gSide->Text("cache.Contains", *url);
        return gScript.contains;
    }
    bool ReadData(const cRZString *url, NetworkFileCacheBuffer **buffer) override
    {
        gSide->Text("cache.ReadData", *url);
        if (!gScript.readData) return false;
        const std::string &data = gScript.cachedData;
        auto *made = new NetworkFileCacheBuffer;
        made->mData = static_cast<char *>(std::malloc(data.size() + 1));
        std::memcpy(made->mData, data.data(), data.size());
        made->mSize = static_cast<uint32_t>(data.size());
        made->mRefs = 1;
        *buffer = made;
        return true;
    }
    bool GetFileName(const cRZString *url, cRZString *name) override
    {
        gSide->Text("cache.GetFileName", *url);
        if (gScript.getFileName) name->mString = gScript.cachedFile;
        return gScript.getFileName;
    }
    uint32_t GetSize(const cRZString *url) override
    {
        gSide->Text("cache.GetSize", *url);
        return gScript.cachedSize;
    }
    bool StoreData(const cRZString *url, const char *data, uint32_t size, bool copy, bool flag, int32_t expires) override
    {
        gSide->Text("cache.StoreData", *url);
        gSide->Text("  data", std::string(data, size));
        gSide->Log("  copy %d flag %d expires %s", copy, flag, TimeText(static_cast<uint32_t>(expires)).c_str());
        return gScript.store;
    }
    bool StoreFile(const cRZString *url, const cRZString *name, bool copy, bool flag, int32_t expires) override
    {
        gSide->Text("cache.StoreFile", *url);
        gSide->Text("  name", *name);
        gSide->Log("  copy %d flag %d expires %s", copy, flag, TimeText(static_cast<uint32_t>(expires)).c_str());
        return gScript.store;
    }
    bool MakeFileName(const cRZString *url, cRZString *name, const cRZString *directory) override
    {
        gSide->Text("cache.MakeFileName", *url);
        gSide->Log("  directory %d", directory != nullptr);
        if (gScript.makeFileName) name->mString = gScript.madeFile;
        return gScript.makeFileName;
    }

private:
    static bool Say(const char *what)
    {
        gSide->Log("cache.%s", what);
        return true;
    }
};
static_assert(sizeof(FakeCache) == sizeof(NetworkFileCache));

class FakeCookies : public cRZCookieManager {
public:
    bool Init() override { return Say("Init"); }
    bool Shutdown() override { return Say("Shutdown"); }
    uint32_t AddRef() override
    {
        Say("AddRef");
        return ++mRefCount;
    }
    uint32_t Release() override
    {
        Say("Release");
        if (--mRefCount != 0) return mRefCount;
        delete this;
        return 0;
    }
    bool SetFile(const cRZString *path) override
    {
        gSide->Text("cookies.SetFile", *path);
        return true;
    }
    bool SetCookie(const std::string *header, const cRZString *url) override
    {
        gSide->Text("cookies.SetCookie", *header);
        gSide->Text("  for", *url);
        return true;
    }
    bool GetCookieHeader(const cRZString *url, std::string *header) override
    {
        gSide->Text("cookies.GetCookieHeader", *url);
        if (gScript.cookie) *header = "name=value; another=one that is longer";
        return gScript.cookie;
    }

private:
    static bool Say(const char *what)
    {
        gSide->Log("cookies.%s", what);
        return true;
    }
};
static_assert(sizeof(FakeCookies) == sizeof(cRZCookieManager));

// A constructor of ours, patched to build the test class `Fake`. That one's own base is built by the same constructor, so
// the patch is taken off meanwhile.
template <class Fake> struct OurConstructor {
    static inline std::optional<shape::CodePatch> patch;
    static inline void *entry = nullptr;
    static inline const char *name = nullptr;

    static void *__fastcall Stand(void *memory)
    {
        gSide->Log("new %s", name);
        patch.reset();
        void *made = ::new (memory) Fake;
        patch.emplace(entry, reinterpret_cast<const void *>(&Stand));
        return made;
    }
};

// Both sides' constructor, stood in for.
template <class Fake> struct ConstructorStandIn {
    shape::CodePatch image;
    ConstructorStandIn(uint32_t rva, const uint8_t &ours, const char *name)
        : image(rva, reinterpret_cast<const void *>(&OurConstructor<Fake>::Stand))
    {
        OurConstructor<Fake>::entry = const_cast<uint8_t *>(&ours);
        OurConstructor<Fake>::name = name;
        OurConstructor<Fake>::patch.emplace(OurConstructor<Fake>::entry,
                                            reinterpret_cast<const void *>(&OurConstructor<Fake>::Stand));
    }
    ~ConstructorStandIn() { OurConstructor<Fake>::patch.reset(); }
};

struct World {
    explicit World(difftest::Context &ctx)
    {
        gScript = Script();
        PrepareTimeZone(ctx);
    }
    svcfx::AllocatorScope allocator; // the messages' blocks
    NoThreads threads;
    ConstructorStandIn<FakeCache> cache{0x97b24b, NetworkFileCache_Constructor, "cache"};
    ConstructorStandIn<FakeCookies> cookies{0x974ad4, cRZCookieManager_Constructor, "cookies"};
    ConstructorStandIn<FakeFTPClient> ftp{0x99477f, cRZFTPClient_Constructor, "ftp"};
};

enum Route { kOwnTables, kHookRows };
constexpr Route kRoutes[] = {kOwnTables, kHookRows};

struct HookedTables {
    hookedtable::HookedTable system{cGZWWWSystem::kVTable, 17};
    hookedtable::HookedTable www{cGZWWWSystem::kWWWVTable, 34};
    hookedtable::HookedTable service{cGZWWWSystem::kServiceVTable, 13};
    hookedtable::HookedTable unknown{cGZWWWSystem::kUnknownVTable, 4};

    void Install(cGZWWWSystem *object) const
    {
        const uint32_t words[] = {system.Word(), www.Word(), service.Word(), unknown.Word()};
        std::memcpy(static_cast<void *>(object), words, sizeof words);
    }
};

// Which of an operation's members the flow has set.
enum OperationState { kDone, kActive, kPending };

const char *ClientName(const cGZWWWSystem *system, const void *client)
{
    if (client == nullptr) return "none";
    if (client == system->mHTTPClient) return "http";
    return client == system->mFTPClient ? "ftp" : "?";
}

void Dump(Side &side, const cGZWWWSystem *system, const cGZWWWOperation &operation, OperationState state)
{
    side.Log("operation %u: kind %u start %s mode %u data %u", operation.mId, operation.mKind, TimeText(operation.mStartTime).c_str(),
             operation.mMode, operation.mUserData);
    side.Text("  url", operation.mUrl);
    if (state != kDone) side.Log("  client %s", ClientName(system, operation.mClient));
    if (state == kActive) side.Log("  request %u", operation.mRequestId);
    if (state == kDone) {
        side.Log("  succeeded %u percent %u file %d", operation.mSucceeded, operation.mPercent, operation.mDataIsFileName);
        side.Text("  data", operation.mData);
    }
}

// A target that reads the system's messages. `readFiles`: also the file a result names.
class Listener : public FakeTarget {
public:
    explicit Listener(const char *name) : FakeTarget(name) {}
    void Received(cIGZMessage2Standard *message) override
    {
        const auto *operation = static_cast<const cGZWWWOperation *>(message->GetVoid3());
        gSide->Log("  from the system %d", message->GetVoid1() == static_cast<cIGZWWWSystem *>(mSystem));
        gSide->Log("  same target %d", operation->mTarget == this);
        if (message->GetType() == cGZWWWSystem::kMessageDone) {
            gSide->Log("  data 2 %u", message->GetData2());
            Dump(*gSide, mSystem, *operation, kDone);
            if (mFinished != nullptr) {
                gSide->Log("  transaction %d", operation->mTransaction == mFinished);
                gSide->Log("  client %s request %u", ClientName(mSystem, operation->mClient), operation->mRequestId);
            }
            if (operation->mDataIsFileName && mReadFiles) gSide->Text("  file", FileText(operation->mData));
        } else {
            const auto *progress = static_cast<const cGZWWWProgress *>(message->GetVoid2());
            gSide->Log("  progress %u of %u, %u%%", progress->mBytesDone, progress->mBytesTotal, progress->mPercent);
            Dump(*gSide, mSystem, *operation, kActive);
        }
    }
    cGZWWWSystem *mSystem = nullptr;
    const void *mFinished = nullptr; // the transaction a client reports as done
    bool mReadFiles = false;
};

struct SideSystem {
    Side &side;
    HookedTables hooked;
    Noise<cGZWWWSystem> memory;
    cGZWWWSystem *system;
    cIGZWWWSystem *www; // the +4 face
    Listener target{"target"};
    Listener other{"other"};

    SideSystem(Side &on, Route route) : side(on)
    {
        gStarted.clear();
        system = side.Code<cGZWWWSystem *(__thiscall *)(void *)>(0x9749b2)(memory.bytes);
        if (side.ours && route == kHookRows) hooked.Install(system);
        www = system;
        system->AddRef(); // the owner's
        target.mSystem = system;
        other.mSystem = system;
    }
    ~SideSystem()
    {
        side.Log("-- destructor");
        side.Code<void(__thiscall *)(cGZWWWSystem *)>(0x974b88)(system);
        FreeWorkers();
        side.Log("target %u other %u", target.mReferences, other.mReferences);
    }
    static void FreeWorkers() // as their threads would
    {
        std::vector<void *> freed;
        for (const auto &[routine, data] : gStarted) {
            if (std::find(freed.begin(), freed.end(), data) != freed.end()) continue;
            freed.push_back(data);
            if (routine == 0x99134b) delete static_cast<cRZHTTPWorker *>(data);
            else delete static_cast<rzftp::cRZFTPWorker *>(data);
        }
        gStarted.clear();
    }

    void Dump()
    {
        side.Log("system: refs %d ready %d 28 %u last %u target %d data %u cookies %d cache %d", system->mRefCount, system->mReady,
                 system->mUnused28, system->mLastOperationId, system->mTarget != nullptr, system->mUserData,
                 system->mUseCookies, system->mUseCache);
        side.Log("ftp started %d", system->mFTPClient->mStarted);
        side.Log("service %08x priority %d %d running %d", system->mServiceId, system->mPriority, system->mTickPriority,
                 system->mRunning);
        side.Log("handlers %u http %d", static_cast<uint32_t>(system->mHandlers.size()),
                 system->mHTTPClient->mTarget == static_cast<cIGZMessageTarget2 *>(system));
        DumpHeaders(side, system->mHeaders);
        DumpLists();
    }
    void DumpLists()
    {
        side.Log("active:");
        for (const cGZWWWOperation &operation : system->mActive) ::Dump(side, system, operation, kActive);
        side.Log("pending:");
        for (const cGZWWWOperation &operation : system->mPending) ::Dump(side, system, operation, kPending);
    }

    uint32_t Request(const std::string &url, uint32_t mode = kDeliverInMemory, uint32_t userData = 7, bool useCache = true)
    {
        const cRZString text(url);
        const uint32_t id = www->RequestText(&text, &target, mode, userData, useCache);
        side.Log("requested %u", id);
        return id;
    }

    cRZHTTPMessage *NewMessage()
    {
        void *block = ::operator new(sizeof(cRZHTTPMessage));
        auto *message = side.Code<cRZHTTPMessage *(__thiscall *)(void *)>(0x98d6c3)(block);
        message->mRefCount = 1;
        return message;
    }
    void Send(uint32_t type, uint32_t data2, void *void2, void *void3)
    {
        cRZMessage2Standard message;
        message.SetType(type);
        if (void2 != nullptr) message.SetVoid2(void2);
        else message.SetData2(data2);
        message.SetVoid3(void3);
        side.Log("handled %d", system->DoMessage(static_cast<cIGZMessage2Standard *>(&message)));
    }
    // The HTTP client reports a request as done.
    void FinishHTTP(uint32_t requestId, bool succeeded, const std::string &url, const std::string *body, bool bodyIsFile,
                    const std::vector<rzhttp::HeaderField> &headers = {})
    {
        cRZHTTPTransaction transaction;
        transaction.mId = requestId;
        transaction.mRequest = NewMessage();
        transaction.mRequest->mUrl.mString = url;
        if (body != nullptr) {
            transaction.mResponse = NewMessage();
            transaction.mResponse->mUrl.mString = url;
            transaction.mResponse->mBody = *body;
            transaction.mResponse->mBodyIsFile = bodyIsFile;
            transaction.mResponse->mHeaders = headers;
        }
        target.mFinished = other.mFinished = &transaction;
        Send(cGZWWWSystem::kMessageHTTPDone, succeeded, nullptr, &transaction);
        target.mFinished = other.mFinished = nullptr;
        for (cRZHTTPMessage *message : {transaction.mRequest, transaction.mResponse}) {
            wwwfx::Dump(side, message);
            if (message != nullptr) side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(message);
        }
    }
    void FinishFTP(uint32_t transferId, bool succeeded, const std::string &file)
    {
        rzftp::cRZFTPTransfer transfer;
        transfer.mId = transferId;
        transfer.mFile.mString = file;
        target.mFinished = other.mFinished = &transfer;
        Send(cGZWWWSystem::kMessageFTPDone, succeeded, nullptr, &transfer);
        target.mFinished = other.mFinished = nullptr;
    }
    uint32_t LastHTTPRequest() const { return system->mHTTPClient->mLastRequestId; }
};

std::string RouteName(Route route) { return route == kOwnTables ? " (own tables)" : " (hook rows)"; }

// ---- the object ----

// Also 0x974b88 (the end) and 0x977d2e (Start).
DIFF_TEST(WWWSystem_Construct, 0x9749b2)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (int i = 0; i < 8; ++i) {
            Compare(ctx, "construct, case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                SideSystem made(side, route);
                side.Log("this %d", made.system == made.memory.Get());
                if (route == kOwnTables) {
                    side.Log("tables %d %d %d %d", HasTable(side, made.system, cGZWWWSystem::kVTable, cGZWWWSystem::OwnVTable()),
                             HasTable(side, made.www, cGZWWWSystem::kWWWVTable, cGZWWWSystem::OwnWWWVTable()),
                             HasTable(side, static_cast<rz::cRZSystemService *>(made.system), cGZWWWSystem::kServiceVTable,
                                      cGZWWWSystem::OwnServiceVTable()),
                             HasTable(side, static_cast<cRZUnknownMT *>(made.system), cGZWWWSystem::kUnknownVTable,
                                      cGZWWWSystem::OwnUnknownVTable()));
                }
                made.Dump();
                side.Log("parts %d %d %d %d", made.www->GetHTTPClient() == made.system->mHTTPClient,
                         made.www->GetFTPClient() == made.system->mFTPClient, made.www->GetCache() == made.system->mCache,
                         made.www->GetCookieManager() == made.system->mCookies);
                if ((i & 1) != 0) side.Log("%d", made.www->Start());
                if ((i & 2) != 0) made.www->SetTarget(&made.target);
                if ((i & 4) != 0) made.Request("http://host/");
                made.Dump();
            });
        }
    }
}

DIFF_TEST(WWWSystem_LastRelease, 0x974f63)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const uint32_t flags : {0u, 1u, 2u, 3u, 4u, 5u, 6u}) {
            Compare(ctx, "delete " + std::to_string(flags) + RouteName(route), [&](Side &side) {
                const HookedTables hooked;
                void *heap = ::operator new(sizeof(cGZWWWSystem));
                auto *system = side.Code<cGZWWWSystem *(__thiscall *)(void *)>(0x9749b2)(heap);
                if (side.ours && route == kHookRows) hooked.Install(system);
                system->AddRef();
                using Deleting = void *(__thiscall *)(void *, uint32_t);
                difftest::FreeRecorder frees;
                if (flags < 4) {
                    void *result = side.Code<Deleting>(0x974f63)(system, flags);
                    frees.Stop();
                    side.Log("this %d", result == heap);
                } else if (flags == 4) { // through the +12 face
                    cRZUnknownMT *face = system;
                    void *result = SlotCode<Deleting>(face, 3)(face, 1);
                    frees.Stop();
                    side.Log("this %d", result == heap);
                } else { // by count, once Shutdown has ended the clients' references
                    cIGZWWWSystem *www = system;
                    www->Init();
                    www->Shutdown();
                    const int32_t left = system->mRefCount;
                    if (flags == 5) www->Release();
                    else system->Release();
                    frees.Stop();
                    side.Log("references %d", left);
                }
                const bool freed = frees.Freed(heap);
                side.Log("freed %d", freed);
                if (!freed) ::operator delete(heap);
            });
        }
    }
}

// With 0x975a60 (AddRef) on every face, and 0x976da8 (Init) and 0x978555 (Shutdown) on two.
DIFF_TEST(WWWSystem_Interfaces, 0x977d5a)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        Compare(ctx, "interfaces" + RouteName(route), [&](Side &side) {
            SideSystem made(side, route);
            cGZWWWSystem *system = made.system;
            rz::cRZSystemService *service = system;
            cRZUnknownMT *unknown = system;
            for (const uint32_t iid : {0u, 1u, cIGZWWWSystem::kIID, uint32_t{cIGZSystemService::kIID}, 0x452294aau, 0x452294abu}) {
                void *found[4] = {};
                side.Log("%08x: %d", iid, system->QueryInterface(iid, &found[0]));
                side.Log("%d", made.www->QueryInterface(iid, &found[1]));
                side.Log("%d", static_cast<cIGZSystemService *>(service)->QueryInterface(iid, &found[2]));
                side.Log("%d", unknown->QueryInterface(iid, &found[3]));
                for (const void *face : found) {
                    side.Log("at %d", face == nullptr ? -1 : static_cast<int>(static_cast<const uint8_t *>(face) - made.memory.bytes));
                }
                side.Log("refs %d", system->mRefCount);
            }
            side.Log("%u", system->AddRef());
            side.Log("%u", made.www->AddRef());
            side.Log("%u", unknown->AddRef());
            side.Log("%u", static_cast<cIGZSystemService *>(service)->AddRef());
            side.Log("%u", system->Release());
            side.Log("%u", made.www->Release());
            side.Log("%u", unknown->Release());
            side.Log("%u", static_cast<cIGZSystemService *>(service)->Release());

            cIGZSystemService *face = service;
            side.Log("id %08x priority %d tick %d", face->GetServiceID(), face->GetServicePriority(), face->GetServiceTickPriority());
            face->SetServiceRunning(true);
            side.Log("running %d", face->IsServiceRunning());
            side.Log("tick %d idle %d", face->OnTick(1), face->OnIdle(1));
            side.Log("%d", face->Init());
            side.Log("ready %d", system->mReady);
            side.Log("%d", face->Shutdown());
            side.Log("ready %d", system->mReady);
            made.Dump();
        });
    }
}

// The +4 face's 0x976494 (GetDirectory), 0x978490 (SetUseCache), 0x978511 (SetUserData), 0x9784f6 and 0x976b92 (the headers)
// and 0x97851e (SetTarget).
DIFF_TEST(WWWSystem_Settings, 0x978396)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const char *directory : {"", "C:\\dir", "C:\\dir\\", "C:/dir/", "x"}) {
            for (const bool stored : {false, true}) {
                Compare(ctx, std::string("settings '") + directory + "'" + RouteName(route), [&](Side &side) {
                    gScript.store = stored;
                    SideSystem made(side, route);
                    cIGZWWWSystem *www = made.www;
                    const cRZString text(directory);
                    side.Log("%d", www->SetDirectory(&text));
                    side.Text("given", text);
                    side.Text("temp", made.system->mHTTPClient->mTempDirectory);
                    side.Text("extension", made.system->mHTTPClient->mTempExtension);
                    side.Text("ftp", made.system->mFTPClient->mDirectory);
                    cRZString got("old");
                    side.Log("%d", www->GetDirectory(&got));
                    side.Text("got", got);

                    for (const bool use : {true, false}) {
                        www->SetUseCookies(use);
                        side.Log("%d %d", www->GetUseCookies(), www->GetUseCache());
                        www->SetUseCache(use);
                        side.Log("%d %d", www->GetUseCookies(), www->GetUseCache());
                    }
                    www->SetUserData(0x1234);
                    side.Log("%x", www->GetUserData());
                    www->SetHeaders({{"Accept-Language", "a language or another"}, {"X", "y"}});
                    DumpHeaders(side, www->GetHeaders());
                    www->SetHeaders({});
                    DumpHeaders(side, www->GetHeaders());
                    www->SetHeaders({{"One", "1"}});

                    for (FakeTarget *to : {&made.target, &made.target, &made.other}) {
                        www->SetTarget(to);
                        side.Log("target %d %d", www->GetTarget() == &made.target, www->GetTarget() == &made.other);
                    }
                    www->SetTarget(nullptr);
                    made.Dump();
                });
                gScript.store = true;
            }
        }
    }
}

DIFF_TEST(WWWSystem_IsCached, 0x976e0c)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (int i = 0; i < 3; ++i) {
            Compare(ctx, "is cached " + std::to_string(i) + RouteName(route), [&](Side &side) {
                gScript.contains = i == 1;
                SideSystem made(side, route);
                NetworkFileCache *cache = made.system->mCache;
                if (i == 2) made.system->mCache = nullptr;
                const cRZString url("http://host/");
                side.Log("%d", made.www->IsCached(&url));
                made.system->mCache = cache;
            });
        }
    }
    gScript.contains = false;
}

DIFF_TEST(WWWSystem_GuessMode, 0x976cbd)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const char *url : {"http://h/a.html", "http://h/a.HTM", "http://h/a.shtml", "http://h/a.asp", "http://h/a.plg",
                                "http://h/a.gif", "http://h/a.htmx", "http://h/", "http://h/dir.htm/file", "http://h/a.html?x=.gif"}) {
            Compare(ctx, std::string("mode of ") + url + RouteName(route), [&](Side &side) {
                SideSystem made(side, route);
                const cRZString text(url);
                cRZURL parsed(&text);
                uint32_t mode = 99;
                side.Log("%d", made.system->GuessMode(&parsed, &mode));
                side.Log("%u", mode);
            });
        }
    }
}

// ---- handlers ----

class FakeHandler : public cIGZWWWProtocolHandler {
public:
    explicit FakeHandler(const char *name) : mName(name) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return Say("AddRef"); }
    uint32_t Release() override { return Say("Release"); }
    bool Init() override
    {
        Say("Init");
        return mInit;
    }
    bool Shutdown() override { return Say("Shutdown"); }
    bool CanLoad(cRZURL *url) override
    {
        gSide->Text(mName, url->mText);
        return mCanLoad;
    }
    bool Load(cRZURL *url, std::string *data) override
    {
        gSide->Text("load", url->mText);
        *data = "what the handler has for this URL";
        return mLoad;
    }
    uint32_t Say(const char *what)
    {
        gSide->Log("%s.%s", mName, what);
        return 1;
    }
    const char *mName;
    bool mInit = true;
    bool mCanLoad = false;
    bool mLoad = true;
};

// Added, asked, and taken away with 0x978192 (RemoveHandler) or 0x97800f (RemoveAllHandlers).
DIFF_TEST(WWWSystem_Handlers, 0x975abf)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (int i = 0; i < 16; ++i) {
            Compare(ctx, "handlers " + std::to_string(i) + RouteName(route), [&](Side &side) {
                FakeHandler first("first"), second("second"), unknown("unknown");
                first.mInit = (i & 1) == 0;
                second.mCanLoad = (i & 2) != 0;
                second.mLoad = (i & 4) != 0;
                SideSystem made(side, route);
                for (FakeHandler *handler : {&first, &second}) side.Log("%d", made.www->AddHandler(handler));
                for (const uint32_t mode : {0u, 4u}) made.Request("http://host/a.html", mode);
                made.Dump();
                made.www->RemoveHandler(&unknown);
                if ((i & 8) != 0) {
                    made.www->RemoveHandler(&second);
                    side.Log("left %u", static_cast<uint32_t>(made.system->mHandlers.size()));
                    made.www->RemoveHandler(&first);
                } else {
                    made.www->RemoveAllHandlers();
                }
                side.Log("left %u", static_cast<uint32_t>(made.system->mHandlers.size()));
                made.www->AddHandler(&second);
                side.Log("%d", made.www->Start());
                side.Log("%d", made.www->Shutdown());
                made.Dump();
            });
        }
    }
}

// ---- requests ----

// Also 0x977042 (RequestFTP); every request made from a text goes through 0x976ffa (RequestText).
DIFF_TEST(WWWSystem_RequestTargets, 0x976e43)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const char *url : {"http://host/a.gif", "https://host/", "ftp://host/file.txt", "news://host/group", "mailto:me@host", "about:blank",
                                "irc://host/", "relative", ""}) {
            for (int i = 0; i < 8; ++i) {
                Compare(ctx, std::string("request ") + url + " " + std::to_string(i) + RouteName(route), [&](Side &side) {
                    SideSystem made(side, route);
                    if ((i & 1) != 0) made.www->SetTarget(&made.other);
                    made.www->SetUserData(0x55);
                    const cRZString text(url);
                    cRZURL parsed(&text);
                    for (const uint32_t mode : {0u, 4u}) {
                        side.Log("%u", made.www->Request(&parsed, (i & 2) != 0 ? &made.target : nullptr, mode, (i & 4) != 0 ? 9 : 0, true));
                    }
                    made.Dump();
                });
            }
        }
        // The four that start a request, on their own.
        Compare(ctx, "requests without a target" + RouteName(route), [&](Side &side) {
            SideSystem made(side, route);
            const cRZString text("http://host/a.gif");
            cRZURL parsed(&text);
            side.Log("%u", made.system->LoadFile(&parsed, nullptr, 0, 1));
            side.Log("%u", made.system->RequestHTTP(&parsed, nullptr, 0, 1, true));
            side.Log("%u", made.system->RequestFTP(&parsed, nullptr, 0, 1));
            side.Log("%u", made.system->RequestNews(&parsed, &made.target, 0, 1));
            const cRZString none("");
            cRZURL empty(&none);
            side.Log("%u", made.system->RequestHTTP(&empty, &made.target, 0, 1, true));
            side.Log("%u", made.system->RequestFTP(&empty, &made.target, 0, 1));
            made.Dump();
        });
    }
}

DIFF_TEST(WWWSystem_RequestHTTP, 0x977325)
{
    const World world(ctx);
    uint32_t fromCache = 0;
    for (const Route route : kRoutes) {
        for (const uint32_t size : {0u, 499999u, 500000u, 1999999u, 2000000u}) {
            for (uint32_t mode = 0; mode < 5; ++mode) {
                for (int i = 0; i < 16; ++i) {
                    const std::string log = Compare(ctx, "http, size " + std::to_string(size) + " mode " + std::to_string(mode) +
                                                             " case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                        gScript = Script();
                        gScript.contains = (i & 1) == 0;
                        gScript.cachedSize = size;
                        gScript.readData = (i & 2) == 0;
                        gScript.getFileName = (i & 4) == 0;
                        gScript.cookie = (i & 8) != 0;
                        SideSystem made(side, route);
                        made.www->SetHeaders({{"Accept", "everything there is"}});
                        made.www->SetUseCache(true);
                        made.www->SetUseCookies((i & 1) != 0);
                        const std::string url = "http://host/dir/page.html";
                        made.Request(url, mode, 1, false);
                        made.Request(url, mode, 2, true);
                        made.www->SetUseCache(false);
                        made.Request(url + "x", mode, 3, true);
                        made.Dump();
                        for (const cRZHTTPTransaction &transaction : made.system->mHTTPClient->mQueue) {
                            wwwfx::Dump(side, transaction.mRequest);
                            side.Log("data %p", transaction.mUserData);
                        }
                        const cRZHTTPWorker *worker = made.system->mHTTPClient->mWorker;
                        side.Log("hold %d", worker != nullptr ? worker->mHoldCount : 99);
                    });
                    if (log.find("cache.ReadData") != std::string::npos) ++fromCache;
                }
            }
        }
    }
    if (fromCache == 0) ctx.Fail("nothing was read from the cache");
    gScript = Script();
}

// ---- files ----

std::string FileURL(std::string path)
{
    std::replace(path.begin(), path.end(), '\\', '/');
    return "file:///" + path;
}

DIFF_TEST(WWWSystem_LoadFile, 0x97712d)
{
    const World world(ctx);
    const InSandbox current;
    const std::string path = SandboxFile("a file.txt");
    for (const Route route : kRoutes) {
        for (const uint32_t size : {0u, 10u, 499999u, 500000u}) {
            MakeFile(path, std::string(size, 'q'));
            for (uint32_t mode = 0; mode < 5; ++mode) {
                for (const std::string &url : {FileURL(path), FileURL(SandboxFile("no such dir\\a%20file.txt")),
                                               FileURL(SandboxFile("no such dir\\none.txt"))}) {
                    Compare(ctx, "file of " + std::to_string(size) + " mode " + std::to_string(mode) + RouteName(route), [&](Side &side) {
                        SideSystem made(side, route);
                        made.target.mReadFiles = true;
                        made.Request(url, mode);
                        made.Request(url, mode, 0);
                        made.Dump();
                    });
                }
            }
        }
        // A file someone else keeps to themselves, and one that cannot be read.
        for (uint32_t mode = 0; mode < 2; ++mode) {
            void *held = difftest::SandboxCreateFile(L"a file.txt", GENERIC_READ, OPEN_EXISTING, 0);
            Compare(ctx, "held file, mode " + std::to_string(mode) + RouteName(route), [&](Side &side) {
                SideSystem made(side, route);
                made.Request(FileURL(path), mode);
            });
            difftest::SandboxCloseFile(held);
            MakeFile(path, "short");
            Compare(ctx, "unreadable file, mode " + std::to_string(mode) + RouteName(route), [&](Side &side) {
                const shape::StandIn read(0x1c2c6e, shape::OurVirtualBody<cRZFile>(&cRZFile::Read), &StandNoTransfer);
                SideSystem made(side, route);
                made.Request(FileURL(path), mode);
            });
        }
    }
    RemoveFile(path);
}

// ---- results ----

// Through 0x9763a5 (DoMessage); the target reads what 0x9782a3 (NotifyDone) sends.
DIFF_TEST(WWWSystem_HTTPDone, 0x975f3a)
{
    const World world(ctx);
    const std::string path = SandboxFile("response.tmp");
    const std::string url = "http://host/dir/page.html";
    struct Case {
        uint32_t size;
        bool isFile;
    };
    const Case cases[] = {{0, false}, {20, false}, {20, true}, {499999, true}, {500000, true}, {1999999, true}, {2000000, true}};
    for (const Route route : kRoutes) {
        gScript = Script();
        gScript.madeFile = SandboxFile("saved.htm");
        for (const Case &c : cases) {
            for (uint32_t mode = 0; mode < 4; ++mode) {
                for (int i = 0; i < 4; ++i) {
                    Compare(ctx, "done, size " + std::to_string(c.size) + " file " + std::to_string(c.isFile) + " mode " +
                                     std::to_string(mode) + " case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                        gScript.makeFileName = i != 1;
                        SideSystem made(side, route);
                        made.www->SetUseCache(i != 2);
                        made.target.mReadFiles = made.other.mReadFiles = i == 0;
                        const uint32_t id = made.Request(url, mode, 1);
                        made.www->SetTarget(&made.other);
                        const cRZString text(url);
                        side.Log("%u", made.www->RequestText(&text, nullptr, mode, 2, true));
                        made.Request("http://host/other.html", mode, 3);
                        made.DumpLists();
                        side.Log("state %u request %u", made.www->GetState(id), made.www->GetHTTPRequestId(id));
                        std::string body(c.size, 'b');
                        if (c.isFile) {
                            MakeFile(path, body);
                            body = path;
                        }
                        made.FinishHTTP(1, true, url, &body, c.isFile, {{"Content-Type", "text/html"}, {"Set-Cookie", "a=1"}});
                        side.Log("state %u request %u", made.www->GetState(id), made.www->GetHTTPRequestId(id));
                        made.Dump();
                        side.Log("files %d %d", FileThere(path), FileThere(gScript.madeFile));
                        RemoveFile(path);
                        RemoveFile(gScript.madeFile);
                    });
                }
            }
        }
        // Failures, and reports about requests nobody waits for.
        gScript.makeFileName = true;
        const std::string text = "the body";
        const std::string missing = SandboxFile("missing.tmp");
        for (int i = 0; i < 8; ++i) {
            Compare(ctx, "failed, case " + std::to_string(i) + RouteName(route), [&](Side &side) {
                SideSystem made(side, route);
                for (int request = 0; request < 2; ++request) made.Request(url, i == 6 ? kDeliverAsFile : kDeliverInMemory);
                switch (i) {
                case 0: made.FinishHTTP(1, false, url, &text, false); break;
                case 1: made.FinishHTTP(1, false, url, nullptr, false); break;
                case 2: made.FinishHTTP(1, true, url, nullptr, false); break;
                case 3: made.FinishHTTP(99, true, url, &text, false); break;
                case 4: made.Send(cGZWWWSystem::kMessageHTTPDone, 1, nullptr, nullptr); break;
                case 5: made.FinishHTTP(1, true, url, &missing, true); break;
                case 6: { // the cache's file cannot be made
                    void *held = difftest::SandboxCreateFile(L"saved.htm", GENERIC_READ, CREATE_ALWAYS, 0);
                    made.FinishHTTP(1, true, url, &text, false);
                    difftest::SandboxCloseFile(held);
                    break;
                }
                default: // the operation lost its target
                    made.system->mActive.front().mTarget = nullptr;
                    made.FinishHTTP(1, true, url, &text, false);
                    break;
                }
                made.Dump();
                RemoveFile(gScript.madeFile);
            });
        }
        MakeFile(path, "short");
        for (const uint32_t mode : {uint32_t{kDeliverInMemory}, uint32_t{kDeliverAsFile}}) {
            Compare(ctx, "no transfer, mode " + std::to_string(mode) + RouteName(route), [&](Side &side) {
                const shape::StandIn read(0x1c2c6e, shape::OurVirtualBody<cRZFile>(&cRZFile::Read), &StandNoTransfer);
                const shape::StandIn write(0x1c3bec, shape::OurVirtualBody<cRZFile>(&cRZFile::Write), &StandNoTransfer);
                SideSystem made(side, route);
                made.Request(url, mode);
                made.FinishHTTP(1, true, url, mode == kDeliverAsFile ? &text : &path, mode != kDeliverAsFile);
            });
        }
        RemoveFile(path);
        RemoveFile(gScript.madeFile);
    }
    gScript = Script();
}

DIFF_TEST(WWWSystem_CacheResponse, 0x97542b)
{
    const World world(ctx);
    using Headers = std::vector<rzhttp::HeaderField>;
    const Headers headers[] = {
        {},
        {{"Pragma", "no-cache"}},
        {{"Pragma", "something else"}},
        {{"Date", "Sun, 06 Nov 1994 08:49:37 GMT"}},
        {{"Expires", "Wed, 07 Nov 2001 08:49:37 GMT"}},
        {{"Date", "Sun, 06 Nov 1994 08:49:37 GMT"}, {"Expires", "0"}},
        {{"Cache-Control", "private"}},
        {{"Cache-Control", "public, No-Cache"}},
        {{"Cache-Control", "max-age=60, no-store"}},
        {{"Cache-Control", "max-age=60"}},
        {{"Cache-Control", "max-age"}, {"Date", "Sun, 06 Nov 1994 08:49:37 GMT"}},
        {{"Cache-Control", "a, b, c, d, e, f, private"}},
        {{"Cache-Control", ""}},
    };
    uint32_t stored = 0;
    for (const Route route : kRoutes) {
        for (const Headers &fields : headers) {
            for (int i = 0; i < 16; ++i) {
                const std::string log = Compare(ctx, "cache response, headers " + std::to_string(&fields - headers) + " case " +
                                                         std::to_string(i) + RouteName(route), [&](Side &side) {
                    gScript.store = (i & 1) == 0;
                    SideSystem made(side, route);
                    made.www->SetUseCache((i & 2) == 0);
                    cRZHTTPTransaction transaction;
                    transaction.mRequest = made.NewMessage();
                    transaction.mResponse = made.NewMessage();
                    transaction.mRequest->mUrl.mString = "http://host/what was asked for";
                    transaction.mResponse->mUrl.mString = "http://host/what came";
                    transaction.mResponse->mHeaders = fields;
                    if ((i & 4) == 0) transaction.mResponse->mBody = "the body, or the file with it";
                    transaction.mResponse->mBodyIsFile = (i & 8) != 0;
                    cGZWWWOperation operation;
                    side.Log("%d", made.system->CacheResponse(&operation, &transaction));
                    transaction.mResponse->mBodyIsFile = false;
                    for (cRZHTTPMessage *message : {transaction.mRequest, transaction.mResponse}) {
                        side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(message);
                    }
                });
                if (log.find("cache.Store") != std::string::npos) ++stored;
            }
        }
        Compare(ctx, "cache response, nothing" + RouteName(route), [&](Side &side) {
            SideSystem made(side, route);
            made.www->SetUseCache(true);
            cGZWWWOperation operation;
            cRZHTTPTransaction transaction;
            side.Log("%d", made.system->CacheResponse(&operation, nullptr));
            side.Log("%d", made.system->CacheResponse(&operation, &transaction));
            transaction.mRequest = made.NewMessage();
            side.Log("%d", made.system->CacheResponse(&operation, &transaction));
            std::swap(transaction.mRequest, transaction.mResponse);
            side.Log("%d", made.system->CacheResponse(&operation, &transaction));
            side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(transaction.mResponse);
        });
    }
    if (stored == 0) ctx.Fail("nothing was stored");
    gScript = Script();
}

DIFF_TEST(WWWSystem_StoreCookies, 0x9781d8)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const bool use : {false, true}) {
            for (const int count : {0, 1, 3, 31, 32, 33}) {
                Compare(ctx, "cookies " + std::to_string(count) + RouteName(route), [&](Side &side) {
                    SideSystem made(side, route);
                    made.www->SetUseCookies(use);
                    cRZHTTPMessage *response = made.NewMessage();
                    response->mUrl.mString = "http://host/";
                    for (int i = 0; i < count; ++i) {
                        response->mHeaders.emplace_back("Set-Cookie", "old " + std::to_string(i));
                        response->mHeaders.emplace_back("Set-Cookie2", "new " + std::to_string(i));
                    }
                    side.Log("%d", made.system->StoreCookies(response));
                    side.Code<uint32_t(__thiscall *)(cRZHTTPMessage *)>(0x99108b)(response);
                });
            }
        }
    }
}

DIFF_TEST(WWWSystem_FTPDone, 0x975cb8)
{
    const World world(ctx);
    const std::string path = SandboxFile("downloaded.zip");
    for (const Route route : kRoutes) {
        for (const uint32_t size : {5u, 500000u}) {
            MakeFile(path, std::string(size, 'z'));
            for (uint32_t mode = 0; mode < 4; ++mode) {
                for (int i = 0; i < 5; ++i) {
                    Compare(ctx, "ftp done, size " + std::to_string(size) + " mode " + std::to_string(mode) + " case " +
                                     std::to_string(i) + RouteName(route), [&](Side &side) {
                        SideSystem made(side, route);
                        const uint32_t id = made.Request("ftp://host/downloaded.zip", mode);
                        side.Log("%u %u %u", made.www->GetState(id), made.www->GetFTPRequestId(id), made.www->GetHTTPRequestId(id));
                        if (i == 4) made.system->mActive.front().mTarget = nullptr;
                        made.system->mActive.front().mData = "left over"; // must not reach the target
                        made.FinishFTP(i == 1 ? 9 : 1, i != 2, i == 3 ? SandboxFile("missing.zip") : path);
                        side.Log("%u", made.www->GetFTPRequestId(id));
                        made.Dump();
                    });
                }
            }
        }
    }
    RemoveFile(path);
}

// 0x97631f and 0x975ea2 (the FTP client's), and 0x978320 (NotifyProgress), whose message the target reads.
DIFF_TEST(WWWSystem_Progress, 0x97631f)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (const char *url : {"http://host/", "ftp://host/file"}) {
            for (int i = 0; i < 5; ++i) {
                Compare(ctx, std::string("progress ") + url + std::to_string(i) + RouteName(route), [&](Side &side) {
                    const bool isFTP = url[0] == 'f';
                    SideSystem made(side, route);
                    made.Request(url);
                    if (i == 2) made.system->mActive.front().mTarget = nullptr;
                    cGZWWWProgress progress = {100, 400, 25};
                    cRZHTTPTransaction transaction;
                    rzftp::cRZFTPTransfer transfer;
                    transaction.mId = transfer.mId = i == 1 ? 5 : 1;
                    void *subject = isFTP ? static_cast<void *>(&transfer) : &transaction;
                    if (isFTP && i == 4) subject = nullptr; // 0x97631f does not check for it
                    made.Send(isFTP ? cGZWWWSystem::kMessageFTPProgress : cGZWWWSystem::kMessageHTTPProgress, 0,
                              i == 3 ? nullptr : &progress, subject);
                    made.Send(0x12345678, 0, nullptr, nullptr); // someone else's
                });
            }
        }
    }
}

// ---- cancelling, and all of it together ----

DIFF_TEST(WWWSystem_CancelAll, 0x975afc)
{
    const World world(ctx);
    for (const Route route : kRoutes) {
        for (int count = 0; count < 5; ++count) {
            Compare(ctx, "cancel all of " + std::to_string(count) + RouteName(route), [&](Side &side) {
                SideSystem made(side, route);
                const char *const urls[] = {"http://host/", "http://host/", "ftp://host/file", "http://host/2"};
                for (int i = 0; i < count; ++i) made.Request(urls[i]);
                side.Log("%u", made.www->CancelAll());
                made.Dump();
                side.Log("%u queued", static_cast<uint32_t>(made.system->mHTTPClient->mQueue.size()));
                side.Log("%u", made.www->CancelAll());
            });
        }
    }
}

// With what is said of an id: 0x976ba8 (GetState), 0x976c96 (FindOperation), 0x976d82 and 0x976474 (the clients' ids).
DIFF_TEST(WWWSystem_RandomCalls, 0x975bb7)
{
    const World world(ctx);
    const std::string path = SandboxFile("a file.txt");
    MakeFile(path, "what is in the file");
    const std::string urls[] = {"http://host/one.html", "http://host/two.gif", "https://host/one.html", "ftp://host/file.zip", FileURL(path),
                                "http://host/one.html", "news://host/group"};
    const char *const names[] = {"request", "cancel", "ask", "http done", "ftp done", "progress", "cancel all", "settings"};
    uint32_t reached[std::size(names)] = {};
    uint32_t cancelled = 0;
    for (const Route route : kRoutes) {
        for (uint32_t seed = 0; seed < 300; ++seed) {
            const std::string log = Compare(ctx, "random calls, seed " + std::to_string(seed) + RouteName(route), [&](Side &side) {
                Rng rng(seed);
                gScript = Script();
                gScript.madeFile = SandboxFile("saved.htm");
                SideSystem made(side, route);
                cIGZWWWSystem *www = made.www;
                for (int step = 0; step < 16; ++step) {
                    const uint32_t action = Below(rng, 2) == 0 ? 0 : Below(rng, static_cast<uint32_t>(std::size(names)));
                    const uint32_t id = Below(rng, made.system->mLastOperationId + 2);
                    const uint32_t requestId = Below(rng, made.LastHTTPRequest() + 2);
                    side.Log("-- %s", names[action]);
                    switch (action) {
                    case 0: made.Request(Pick(rng, urls), Below(rng, 5), Below(rng, 3), Below(rng, 2) != 0); break;
                    case 1: side.Log("cancelled %d", www->Cancel(id)); break;
                    case 2: {
                        const cGZWWWOperation *found = www->FindOperation(id);
                        side.Log("state %u http %u ftp %u found %u", www->GetState(id), www->GetHTTPRequestId(id), www->GetFTPRequestId(id),
                                 found != nullptr ? found->mId : 0);
                        break;
                    }
                    case 3: {
                        const std::string body = "the response";
                        made.FinishHTTP(requestId, Below(rng, 4) != 0, Pick(rng, urls), Below(rng, 4) != 0 ? &body : nullptr, false);
                        RemoveFile(gScript.madeFile);
                        break;
                    }
                    case 4: made.FinishFTP(requestId, Below(rng, 3) != 0, path); break;
                    case 5: {
                        cGZWWWProgress progress = {Below(rng, 100), 100, Below(rng, 100)};
                        cRZHTTPTransaction transaction;
                        transaction.mId = requestId;
                        made.Send(cGZWWWSystem::kMessageHTTPProgress, 0, &progress, &transaction);
                        break;
                    }
                    case 6: side.Log("%u", www->CancelAll()); break;
                    default:
                        www->SetUseCache(Below(rng, 2) != 0);
                        www->SetUseCookies(Below(rng, 2) != 0);
                        gScript.contains = Below(rng, 3) == 0;
                        gScript.cookie = Below(rng, 2) != 0;
                        break;
                    }
                    made.DumpLists();
                }
                made.Dump();
            });
            for (size_t i = 0; i < std::size(names); ++i) {
                if (log.find(std::string("-- ") + names[i] + "\n") != std::string::npos) ++reached[i];
            }
            if (log.find("cancelled 1") != std::string::npos) ++cancelled;
        }
    }
    for (size_t i = 0; i < std::size(names); ++i) {
        if (reached[i] == 0) ctx.Fail("never reached: %s", names[i]);
    }
    if (cancelled == 0) ctx.Fail("nothing was cancelled");
    RemoveFile(path);
    gScript = Script();
}

// The system with its real parts: one page asked for, answered, cached and asked for again, with its cookies.
DIFF_TEST(WWWSystem_AllTogether, 0x9749b2)
{
    PrepareTimeZone(ctx);
    const svcfx::AllocatorScope allocator;
    const NoThreads threads;
    const WideFunctions files;
    const InSandbox current;
    const std::string directory = SandboxFile("web");
    const std::string url = "http://www.host.com/dir/page.html";
    const std::string body = "the page";
    CreateDirectoryA(directory.c_str(), nullptr);
    for (const Route route : kRoutes) {
        for (const uint32_t mode : {uint32_t{kDeliverInMemory}, uint32_t{kDeliverAsFile}}) {
            const std::string log = Compare(ctx, "all together, mode " + std::to_string(mode) + RouteName(route), [&](Side &side) {
                {
                    SideSystem made(side, route);
                    made.www->SetUseCache(true);
                    const cRZString text(directory);
                    side.Log("directory %d", made.www->SetDirectory(&text));
                    side.Log("started %d", made.www->Start());
                    made.Request(url, mode);
                    made.FinishHTTP(1, true, url, &body, false, {{"Content-Type", "text/html"}, {"Set-Cookie", "a=1"}});
                    const cRZString asked(url);
                    side.Log("cached %d", made.www->IsCached(&asked));
                    // As the cache would have it with a lifetime (ORIGINAL-BUG at 0x97542b).
                    made.www->GetCache()->StoreData(&asked, "kept", 4, true, true, 1000);
                    side.Log("cached %d", made.www->IsCached(&asked));
                    if (mode == kDeliverInMemory) made.Request(url, mode);
                    made.Request(url + "?other", mode);
                    for (const cRZHTTPTransaction &transaction : made.system->mHTTPClient->mQueue) wwwfx::Dump(side, transaction.mRequest);
                    made.www->GetCache()->Remove(&asked);
                    side.Log("%d", made.www->Shutdown());
                }
                for (const char *file : {"FileCache.ini", "CookieData.ini"}) RemoveFile(directory + "\\" + file);
                side.Log("%u files left", RemoveCacheFiles(directory));
                side.log = WithTimesFromNow(side.log); // the cache names its files with the time
            });
            if (log.find("a=1") == std::string::npos) ctx.Fail("no cookie was sent");
            if (log.find("cached 1") == std::string::npos) ctx.Fail("nothing was cached");
        }
    }
    RemoveDirectoryW(difftest::SandboxPath(L"web").c_str());
}

// ---- the records ----

DIFF_TEST(WWWSystem_Operation, 0x974e71)
{
    Compare(ctx, "operation", [&](Side &side) {
        Noise<cGZWWWOperation> memory, copyMemory;
        const auto construct = side.Code<cGZWWWOperation *(__thiscall *)(void *)>(0x974989);
        cGZWWWOperation *operation = construct(memory.bytes);
        cGZWWWOperation *copy = construct(copyMemory.bytes);
        side.Log("this %d", operation == memory.Get());
        side.Text("url", operation->mUrl);
        side.Log("url refs %u", operation->mUrl.mRefCount);
        side.Text("data", operation->mData);
        int client = 0;
        FakeTarget target;
        operation->mId = 1;
        operation->mKind = cGZWWWOperation::kFTP;
        operation->mUrl.mString = "a URL that is longer than the string itself";
        operation->mUrl.mRefCount = 5;
        operation->mSucceeded = 2;
        operation->mStartTime = 3;
        operation->mPercent = 4;
        operation->mMode = 5;
        operation->mDataIsFileName = true;
        operation->mData = "data that is longer than the string itself";
        operation->mRequestId = 6;
        operation->mTransaction = &client;
        operation->mClient = &target;
        operation->mTarget = &target;
        operation->mUserData = 7;
        const auto assign = side.Code<cGZWWWOperation *(__thiscall *)(cGZWWWOperation *, const cGZWWWOperation *)>(0x974e71);
        side.Log("returned %d", assign(copy, operation) == copy);
        side.Log("%u %u %u %u %u %u %d %u %d %d %d %u refs %u", copy->mId, copy->mKind, copy->mSucceeded, copy->mStartTime, copy->mPercent,
                 copy->mMode, copy->mDataIsFileName, copy->mRequestId, copy->mTransaction == &client, copy->mClient == &target,
                 copy->mTarget == &target, copy->mUserData, copy->mUrl.mRefCount);
        side.Text("url", copy->mUrl);
        side.Text("data", copy->mData);
        for (cGZWWWOperation *made : {operation, copy}) side.Code<void(__thiscall *)(cGZWWWOperation *)>(0x974b6d)(made);
    });
}

} // namespace
