// The functions of one FTP connection (rz/cRZFTPClientLowLevel.cpp) and the small ones it needs, each called by itself. The whole
// thread is in tests/rz_ftp_worker.cpp, whose narrowings of 0x997cd6 and 0x9968a4 hold here as well.
//
// Narrowed: 0x9989a1 gets the commands 101, 102 and 104, and some that it ignores. The others up to 113 are set nowhere but in
// the functions that it alone calls (0x996ed5, 0x995d9c, 0x99666a, 0x995f1d, 0x9974aa, 0x9958fd, 0x996125, 0x995a48, 0x995bf2),
// and the thread it runs on starts only with mAsync set, which 0x994814 and 0x998616 clear and nothing sets.
#include "rz_ftp_worker_fakes.h"

#include "fuzz_helpers.h"

#include <iterator>
#include <string>

namespace {

using namespace ftpfx;

bool Has(const std::string &log, const char *text) { return log.find(text) != std::string::npos; }

// A connection as Connect leaves it.
void BeConnected(Network &net, Connection &connection)
{
    const SOCKET handle = net.Add();
    net.Find(handle)->connected = true;
    connection.mControl.mHandle = handle;
    connection.mControl.mState = cIGZNetStreamSocket::kStateConnected;
    connection.mState = Connection::kIdle;
    connection.mInitialized = true;
}

void DumpStarted(Side &side, const void *connection)
{
    for (const auto &[routine, data] : gStarted) side.Log("started 0x%x with it %d", routine, data == connection);
    gStarted.clear();
}

} // namespace

// The object: 0x994814 with every member over noise, 0x994ad5, 0x998514, 0x997847 and the slots 0 to 4 (2 to 4 are hooked by
// misc/ClassesRound3).
DIFF_TEST(FTPConnection_Lifetime, 0x994814)
{
    FTPWorld world;
    for (const bool viaHooks : {false, true}) {
        for (int i = 0; i < 16; ++i) {
            Compare(ctx, "connection object, case " + std::to_string(i), [&](Side &side) {
                world.Reset();
                Network net(i);
                net.answer = [](Network &on, Network::Socket &control, const std::string &command) { AnswerFTP(on, control, command, {}); };
                ConnectionTarget target;
                SideConnection made(side, viaHooks);
                net.watched = target.connection = made.connection;
                side.Log("this %d", made.connection == made.memory.Get());
                if (!viaHooks) side.Log("table %d", HasTable(side, made.connection, Connection::kVTable, Connection::OwnVTable()));
                made.Dump();
                for (const uint32_t iid : {0u, 1u, 2u}) {
                    void *found = nullptr;
                    side.Log("%08x: %d", iid, made->QueryInterface(iid, &found));
                    side.Log("found %d", found == made.connection);
                }
                side.Log("%u", made->AddRef());
                side.Log("%u", made->Release());
                if ((i & 1) != 0) side.Log("%d", made.Call<bool>(0x997847));
                if ((i & 2) != 0) made.Call<void>(0x9981fc, static_cast<cIGZMessageTarget2 *>(&target));
                if ((i & 4) != 0) {
                    BeConnected(net, *made.connection);
                    if ((i & 1) == 0) made->mInitialized = false;
                }
                if ((i & 8) != 0) {
                    made->mData.mHandle = net.Add();
                    made->mListener.mHandle = net.Add();
                    made->mReceivedSize = 7;
                    made->mUnused228 = 8;
                    made->mCommand = made->mConnectStep = made->mTransferStep = 9;
                    for (int again = 0; again < 2; ++again) {
                        side.Log("%d", made.Call<bool>(0x998514));
                        made.Dump();
                    }
                }
                made.Destroy(); // shut down by itself when it was not
                side.Log("%u still open, target %u", static_cast<uint32_t>(net.sockets.size()), target.mReferences);
            });
        }
        for (int how = 0; how < 4; ++how) { // on the heap: flags 0 and 1, Destroy, the last Release
            Compare(ctx, "connection object freed, case " + std::to_string(how), [&](Side &side) {
                using Deleting = void *(__thiscall *)(void *, uint32_t);
                Network net(how);
                SideConnection made(side, viaHooks); // for its table
                void *heap = ::operator new(sizeof(Connection));
                Connection *connection = made.Build(heap, viaHooks);
                connection->AddRef();
                difftest::FreeRecorder frees;
                if (how < 2) SlotCode<Deleting>(connection, 3)(connection, how);
                else if (how == 2) connection->Destroy();
                else connection->Release();
                frees.Stop();
                const bool freed = frees.Freed(heap);
                side.Log("freed %d", freed);
                if (!freed) ::operator delete(heap);
            });
        }
    }
}

// 0x9981fc, 0x998336, 0x998238, 0x998228 and 0x998021.
DIFF_TEST(FTPConnection_Members, 0x998021)
{
    FTPWorld world;
    struct Listener : FakeTarget {
        void Received(cIGZMessage2Standard *message) override
        {
            gSide->Log("  %x %x %x", message->GetData1(), message->GetData2(), message->GetData3());
        }
    };
    for (uint32_t i = 0; i < 16; ++i) {
        Compare(ctx, "members, case " + std::to_string(i), [&](Side &side) {
            world.Reset();
            Network net(i);
            Listener first, second;
            SideConnection made(side);
            cIGZMessageTarget2 *const targets[] = {&first, &first, &second, nullptr};
            for (cIGZMessageTarget2 *target : targets) {
                made.Call<void>(0x9981fc, target);
                side.Log("target %d", made->mTarget == target);
                auto *pointer = reinterpret_cast<void *>(0x123450);
                made.Call<void>(0x998021, 0x57386900 + i, 1u, (i & 1) != 0 ? pointer : nullptr, 2u, (i & 2) != 0 ? pointer : nullptr, 3u,
                                (i & 4) != 0 ? pointer : nullptr);
            }
            made.Call<void>(0x998336, i * 7);
            StillClock::now += i;
            made.Call<void>(0x998228);
            made->mHost.mString = "a host";
            made->mPort = 0x1234;
            made.Call<void>(0x998238, 0x0a000001 * i, static_cast<uint16_t>((i & 1) != 0 ? 0x5678 : 0));
            made.Dump();
        });
    }
}

// 0x998344, 0x9983c2, 0x998440, 0x998593, 0x9985d5 and 0x9985b4, in any order.
DIFF_TEST(FTPConnection_Sockets, 0x998440)
{
    FTPWorld world;
    uint32_t failed = 0, opened = 0;
    for (const uint32_t seed : fuzz::Seeds(600)) {
        const std::string log = Compare(ctx, "sockets, seed " + std::to_string(seed), [&](Side &side) {
            world.Reset();
            Network net(seed);
            net.faults = Pick(net.rng, {0u, 100u, 300u});
            SideConnection made(side);
            for (uint32_t i = Below(net.rng, 12); i != 0; --i) {
                const uint32_t rva = Pick(net.rng, {0x998344u, 0x9983c2u, 0x998440u, 0x998440u, 0x998593u, 0x9985d5u, 0x9985b4u});
                side.Log("0x%x", rva);
                side.Log("%s %d", rva <= 0x998440 ? "opened" : "closed", made.Call<bool>(rva));
            }
            made.Dump();
            side.Log("%u still open", static_cast<uint32_t>(net.sockets.size()));
        });
        failed += Has(log, "opened 0");
        opened += Has(log, "opened 1");
    }
    fuzz::RequireOccurred(ctx, "a socket that is not opened", failed, 50);
    fuzz::RequireOccurred(ctx, "a socket opened", opened, 50);
}

// 0x997ebb, 0x997cd6 and 0x997e63.
DIFF_TEST(FTPConnection_Replies, 0x997cd6)
{
    FTPWorld world;
    uint32_t read = 0, failed = 0, partial = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        const std::string log = Compare(ctx, "replies, seed " + std::to_string(seed), [&](Side &side) {
            world.Reset();
            Network net(seed);
            Rng &rng = net.rng;
            net.faults = Pick(rng, {0u, 0u, 60u});
            net.pieceSize = Pick(rng, {0x800u, 60u, 5u, 1u});
            SideConnection made(side);
            BeConnected(net, *made.connection);
            if (Below(rng, 20) == 0) made->mState = Connection::kDisconnected;
            made->mTimeout = Pick(rng, {0u, 1500u, 15000u});
            Network::Socket &control = *net.Find(made->mControl.mHandle);
            for (uint32_t i = Below(rng, 6); i != 0; --i) {
                if (Below(rng, 6) == 0) control.incoming += Letters(rng, Below(rng, 8)) + Pick(rng, {"\n", "\r\n", "- \r\n", " x\n"});
                else control.incoming += Reply(rng, Pick(rng, {"220", "150", "599", "007", "-12", "+31", " 40", "2x0"}), "text", 60);
                if (Below(rng, 30) == 0) control.incoming += std::string("22\0 \r\n", 6);
            }
            control.closing = Below(rng, 2) == 0;
            const cRZString command(Pick(rng, {"", "NOOP\r\n", "RETR a file with a longer name\r\n"}));
            side.Log("sent %d", made.Call<bool>(0x997ebb, &command));
            for (uint32_t i = Below(rng, 8); i != 0; --i) {
                int32_t category = -7, code = -8;
                if (Below(rng, 3) != 0) {
                    bool isLast = true;
                    side.Log("line %d", made.Call<bool>(0x997cd6, &category, &code, &isLast));
                    side.Log("last %d", isLast);
                } else {
                    side.Log("reply %d", made.Call<bool>(0x997e63, &category, &code));
                }
                side.Log("%d %d", category, code);
                side.Text("text", made->mReply);
            }
            made.Dump();
        });
        read += Has(log, "line 1") || Has(log, "reply 1");
        failed += Has(log, "line 0") || Has(log, "reply 0");
        partial += Has(log, "  takes ");
    }
    fuzz::RequireOccurred(ctx, "a reply read", read, 200);
    fuzz::RequireOccurred(ctx, "no reply", failed, 200);
    fuzz::RequireOccurred(ctx, "a command sent in part", partial, 5);
}

DIFF_TEST(FTPConnection_ParseSystem, 0x998277)
{
    FTPWorld world;
    for (const char *reply :
         {"", "215 UNIX Type: L8", "UNIX", "215 unix", "215 Windows_NT", "215 WINDOWS NT Type: L8", "215 WINDOWS NT", "215 MultiNet", "215 VMS",
          "VMS", "215 PC Type: L8", "215 PC Type: A", "UNIX like Windows_NT", "MultiNet UNIX", "VMS MultiNet", "PC Type: L8 VMS",
          "UNIX on WINDOWS NT Type: L8", "215 something else"}) {
        Compare(ctx, std::string("system ") + reply, [&](Side &side) {
            Network net(1);
            SideConnection made(side);
            made->mServerSystem = 5;
            const cRZString text(reply);
            side.Log("%d", made.Call<bool>(0x998277, &text));
            side.Log("system %u", made->mServerSystem);
        });
    }
}

DIFF_TEST(FTPConnection_FileNameOf, 0x995881)
{
    const std::string tooLong(300, 'n');
    const std::string paths[] = {
        "", "file", "file.txt", "/pub/file.tar.gz", "/pub/", "c:\\dir\\file.x", "c:file", "/pub.d/file", ".hidden", "a/b\\c.d;type=i",
        "/a longer name than fits.text", "/" + tooLong + "." + tooLong, std::string("cut\0off", 7)};
    for (const std::string &path : paths) {
        Compare(ctx, "file name of " + path.substr(0, 40), [&](Side &side) {
            std::string name = "before";
            side.Code<void(__cdecl *)(const std::string *, std::string *)>(0x995881)(&path, &name);
            side.Text("name", name);
        });
    }
}

// 0x99785a, and 0x994d55 and 0x994d4d on what it leaves.
DIFF_TEST(FTPConnection_Connect, 0x99785a)
{
    FTPWorld world;
    uint32_t loggedIn = 0, refused = 0, failed = 0, accounts = 0, threads = 0;
    for (const uint32_t seed : fuzz::Seeds(2500)) {
        const std::string log = Compare(ctx, "connect, seed " + std::to_string(seed), [&](Side &side) {
            world.Reset();
            Network net(seed);
            Rng &rng = net.rng;
            const ServerManners manners{Pick(rng, {0u, 15u, 40u}), Pick(rng, {0u, 10u})};
            net.answer = [manners](Network &on, Network::Socket &control, const std::string &command) {
                AnswerFTP(on, control, command, manners);
            };
            net.greeting = Reply(rng, Pick(rng, {"220", "421"}), "ready", manners.odd);
            net.faults = Pick(rng, {0u, 0u, 30u});
            ConnectionTarget target;
            SideConnection made(side);
            Connection &connection = *made.connection;
            net.watched = target.connection = &connection;
            connection.mInitialized = true;
            connection.mAccount.mString = "the account";
            connection.mCurrentDirectory = "from before";
            connection.mMode = Connection::kModeImage;
            connection.mHost.mString = Pick(rng, {"", "www.sims.example", "zero.example", "unknown.example", "10.0.0.7", "167772167"});
            if (Below(rng, 3) != 0) connection.mAddress.SetAddress(0x0500000a);
            if (Below(rng, 3) == 0) connection.mAddress.mPort = 0x4b08;
            if (Below(rng, 30) == 0) connection.mUser.mString.erase();
            if (Below(rng, 30) == 0) connection.mUser.mString = Letters(rng, 1100);
            if (Below(rng, 20) == 0) connection.mState = Below(rng, 5);
            if (Below(rng, 4) != 0) connection.SetTarget(&target);
            if (Below(rng, 5) == 0) made.Call<bool>(0x998344);
            connection.mAsync = Below(rng, 6) == 0;
            connection.mAsyncRunning = Below(rng, 2) == 0;
            side.Log("connected %d", made.Call<bool>(0x99785a));
            DumpStarted(side, &connection);
            made.Dump();
            connection.mAsyncRunning = Below(rng, 2) == 0;
            switch (Below(rng, 3)) {
            case 0: side.Log("%d", made.Call<bool>(0x994d55, false)); break;
            case 1: side.Log("%d", made.Call<bool>(0x994d55, true)); break;
            default: side.Log("%d", made.Call<bool>(0x994d4d)); break;
            }
            DumpStarted(side, &connection);
            made.Dump();
            connection.SetTarget(nullptr);
            world.lookups.Dump(side);
        });
        loggedIn += Has(log, "connected 1") && Has(log, " 228 0 state 2 ");
        refused += Has(log, "connected 1") && Has(log, "SYST") && !Has(log, " 228 0 state 2 ");
        failed += Has(log, "connected 0");
        accounts += Has(log, "ACCT");
        threads += Has(log, "started 0x9989a1 with it 1");
    }
    fuzz::RequireOccurred(ctx, "a login", loggedIn, 200);
    fuzz::RequireOccurred(ctx, "a login refused", refused, 50);
    fuzz::RequireOccurred(ctx, "no connection", failed, 200);
    fuzz::RequireOccurred(ctx, "an account asked for", accounts, 30);
    fuzz::RequireOccurred(ctx, "a call left to a thread", threads, 50);
}

DIFF_TEST(FTPConnection_GetFile, 0x9968a4)
{
    FTPWorld world;
    const InSandbox inSandbox;
    uint32_t whole = 0, replaced = 0, failed = 0, progress = 0, modes = 0, threads = 0;
    for (const uint32_t seed : fuzz::Seeds(800)) { // with a file each
        const std::string log = Compare(ctx, "file, seed " + std::to_string(seed), [&](Side &side) {
            world.Reset();
            Network net(seed);
            Rng &rng = net.rng;
            const ServerManners manners{Pick(rng, {0u, 0u, 10u}), Pick(rng, {0u, 0u, 15u})};
            net.answer = [manners](Network &on, Network::Socket &control, const std::string &command) {
                AnswerFTP(on, control, command, manners);
            };
            net.faults = Pick(rng, {0u, 0u, 20u});
            net.pieceSize = Pick(rng, {0x800u, 0x800u, 0x123u});
            net.breaksOff = Below(rng, 10) == 0;
            net.file = Letters(rng, FileSize(rng));
            if (Below(rng, 12) == 0) gWritesLeft = static_cast<int>(Below(rng, 4));
            ConnectionTarget target;
            SideConnection made(side);
            Connection &connection = *made.connection;
            net.watched = target.connection = &connection;
            BeConnected(net, connection);
            if (Below(rng, 20) == 0) connection.mState = Below(rng, 5);
            if (Below(rng, 4) != 0) connection.SetTarget(&target);
            connection.mWantedMode = Pick(rng, {200u, 201u, 202u, 203u, 203u, 203u});
            connection.mMode = Pick(rng, {200u, 201u, 201u, 203u});
            connection.mBytesTransferred = 99;
            connection.mAsync = Below(rng, 12) == 0;
            connection.mAsyncRunning = Below(rng, 2) == 0;
            StillClock::now += Below(rng, 100);

            const std::string locals[] = {SandboxFile("local.bin"), SandboxFile(""), "in the current one", SandboxFile("none\\x")};
            const cRZString local(Pick(rng, locals));
            const bool withLocal = Below(rng, 4) != 0;
            // Without a name on either side the file would have an empty path, which the sandbox does not let through.
            const cRZString remote(withLocal ? Pick(rng, {"/pub/file.txt", "name only", "/pub/", ""}) : Pick(rng, {"/pub/file.txt", "name only"}));
            const bool overOld = withLocal && (local.mString == locals[0] || local.mString == locals[2]) && Below(rng, 2) == 0;
            if (overOld) MakeFile(local.mString, Letters(rng, Below(rng, 0x2000)));
            side.Log("over an old file %d", overOld);
            for (int again = 0; again < 2; ++again) {
                side.Log("got %d", made.Call<bool>(0x9968a4, &remote, withLocal ? &local : nullptr));
                DumpStarted(side, &connection);
                side.Log("local %d", connection.mLocalArgument == &local);
                made.Dump();
                TakeFile(side, connection.mLocalPath);
                side.Log("%u still open", static_cast<uint32_t>(net.sockets.size()));
            }
            if (overOld) TakeFile(side, local.mString); // when it was not touched
            connection.SetTarget(nullptr);
        });
        whole += Has(log, "got 1") && Has(log, "RETR");
        replaced += Has(log, "got 1") && Has(log, "over an old file 1");
        failed += Has(log, "got 0");
        progress += Has(log, "type 5738692f");
        modes += Has(log, "TYPE A") || Has(log, "TYPE E");
        threads += Has(log, "started 0x9989a1 with it 1");
    }
    fuzz::RequireOccurred(ctx, "a file received", whole, 200);
    fuzz::RequireOccurred(ctx, "an old file replaced", replaced, 30);
    fuzz::RequireOccurred(ctx, "no file", failed, 80);
    fuzz::RequireOccurred(ctx, "progress told of", progress, 50);
    fuzz::RequireOccurred(ctx, "a mode other than image", modes, 50);
    fuzz::RequireOccurred(ctx, "a call left to a thread", threads, 20);
}

// 0x99571a, and 0x9989a1 as the thread it starts would call it.
DIFF_TEST(FTPConnection_RunCommand, 0x9989a1)
{
    FTPWorld world;
    const InSandbox inSandbox;
    for (const uint32_t command : {100u, 101u, 102u, 104u, 114u}) {
        for (uint32_t state = 0; state <= 4; ++state) {
            for (const bool withLocal : {false, true}) {
                Compare(ctx, "command " + std::to_string(command) + ", state " + std::to_string(state), [&](Side &side) {
                    world.Reset();
                    Network net(state);
                    net.answer = [](Network &on, Network::Socket &control, const std::string &text) { AnswerFTP(on, control, text, {}); };
                    net.file = "the file's content";
                    ConnectionTarget target;
                    SideConnection made(side);
                    Connection &connection = *made.connection;
                    net.watched = target.connection = &connection;
                    if (state != Connection::kDisconnected) BeConnected(net, connection);
                    connection.mInitialized = true;
                    connection.mState = state;
                    connection.mAddress.SetAddress(0x0500000a);
                    connection.SetTarget(&target);
                    connection.mAsync = connection.mAsyncRunning = true;
                    connection.mCommand = command;
                    connection.mArgument.mString = "/pub/remote.txt";
                    const cRZString local("local.txt");
                    if (withLocal) connection.mLocalArgument = &local;
                    made.Call<void>(0x99571a);
                    DumpStarted(side, &connection);
                    side.Log("%u", side.Code<uint32_t(__stdcall *)(void *)>(0x9989a1)(&connection));
                    made.Dump();
                    for (const char *file : {"local.txt", "remote.txt"}) {
                        TakeFile(side, file);
                    }
                    connection.SetTarget(nullptr);
                });
            }
        }
    }
}

// cRZNetAddress: 0x998b64, 0x998b69 and 0x998b8f.
DIFF_TEST(FTPConnection_AddressBytes, 0x998b69)
{
    for (const uint32_t seed : fuzz::Seeds(200)) {
        Compare(ctx, "address " + std::to_string(seed), [&](Side &side) {
            Rng rng(seed);
            const auto port = static_cast<uint16_t>(rng());
            const cRZNetAddress address(port, rng());
            side.Log("%04x", side.Code<uint16_t(__thiscall *)(const cRZNetAddress *)>(0x998b64)(&address));
            for (int32_t i = 0; i < 4; ++i) {
                side.Log("%02x %02x", side.Code<uint8_t(__thiscall *)(const cRZNetAddress *, int32_t)>(0x998b69)(&address, i),
                         side.Code<uint8_t(__thiscall *)(const cRZNetAddress *, int32_t)>(0x998b8f)(&address, i));
            }
        });
    }
}

// cRZNameLookup's Lookup of a plain text, 0x99930f.
DIFF_TEST(FTPConnection_LookupText, 0x99930f)
{
    FTPWorld world;
    for (const char *name : {"www.sims.example", "zero.example", "unknown.example", "10.0.0.7", ""}) {
        for (int variant = 0; variant < 8; ++variant) {
            Compare(ctx, std::string("lookup of ") + name + " " + std::to_string(variant), [&](Side &side) {
                world.Reset();
                Network net(1);
                FakeTarget target;
                {
                    cRZNameLookup lookup;
                    lookup.Init();
                    uint32_t request = 77, address = 88;
                    using LookupFn = uint32_t(__thiscall *)(cRZNameLookup *, const char *, uint32_t *, cIGZMessageTarget2 *, uint32_t *);
                    side.Log("%u", side.Code<LookupFn>(0x99930f)(&lookup, name, (variant & 1) != 0 ? &request : nullptr,
                                                                (variant & 2) != 0 ? &target : nullptr, (variant & 4) != 0 ? &address : nullptr));
                    side.Log("request %u address %08x", request, address);
                    world.lookups.Dump(side);
                    world.lookups.Reset();
                }
                side.Log("target %u", target.mReferences);
            });
        }
    }
}
