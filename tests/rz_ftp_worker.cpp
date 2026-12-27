// cRZFTPClient's worker thread (rz/cRZFTPClientWorker.cpp): whole runs through its routine 0x9985f6 against a made-up FTP server
// (rz_ftp_worker_fakes.h), with the connection (rz/cRZFTPClientLowLevel.cpp) and the stream sockets each side's own. The routine
// is called here, on the test's thread; what other threads would do meanwhile, the fakes do. tests/rz_ftp_worker_parts.cpp has
// the connection's functions one by one.
//
// Narrowed, for what the original does after its data is freed (DEVIATION(ub-fix) in the source) or never ends:
// 0x998616 lets the lock go once it has found the queue empty, and takes it again to delete the worker: nothing is queued then,
// and that others could see the worker without a transfer in between (WithoutTheGap) is not compared.
// 0x997cd6 gets no line of 2048 bytes or more: it asks for the 0 bytes that are left in its buffer, for good.
// 0x9968a4 gets no server that announces a file and does not connect: accept would wait for good. Here it fails.
#include "rz_ftp_worker_fakes.h"

#include "fuzz_helpers.h"
#include "vt_pairs.h"

#include <string>

namespace {

using namespace ftpfx;

const vtpair::Entry kVtPairs[] = {
    {"cRZFTPClientLowLevel", Connection::kVTable, &Connection::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The worker's SleepMicroseconds: while it is held.
Worker *gHeld;
void __cdecl StandSleep(uint32_t microseconds)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("sleep %u, locked %d", microseconds, LoggedLocks::Held());
    --gHeld->mHoldCount;
}

struct Counts {
    uint32_t status[8] = {}, progress = 0;
};

// The client's: what cGZWWWSystem would hear.
class ClientTarget : public FakeTarget {
public:
    ClientTarget(const Client *client, Counts &counts) : FakeTarget("system"), mClient(client), mCounts(counts) {}
    void Received(cIGZMessage2Standard *message) override
    {
        const difftest::NotCounted bookkeeping;
        const auto *transfer = static_cast<const Transfer *>(message->GetVoid3());
        gSide->Log("  from the client %d, at work on it %d, running %d", message->GetVoid1() == mClient,
                   mClient->mWorker->mCurrent == transfer, mClient->mWorker->mRunning);
        Dump(*gSide, *transfer);
        if (message->GetType() == Client::kMessageProgress) {
            const auto *progress = static_cast<const cRZTransferProgress *>(message->GetVoid2());
            gSide->Log("  %u of %u, %u%%", progress->mBytesDone, progress->mBytesTotal, progress->mPercent);
            mCounts.progress += gSide->ours;
            return;
        }
        gSide->Log("  worked %u", message->GetData2());
        mCounts.status[transfer->mStatus % 8] += gSide->ours;
        TakeFile(*gSide, transfer->mFile.mString);
    }

private:
    const Client *mClient;
    Counts &mCounts;
};

const char *const kUrls[] = {
    "ftp://www.sims.example/pub/file.txt", "ftp://www.sims.example/pub/file.txt", "ftp://10.0.0.7/number.dat",
    "ftp://WWW.Sims.example/again",        "ftp://other.example:2121/a/b.c.zip",  "ftp://user:password@other.example/x.bin",
    "ftp://168430090/digits.txt",          "ftp://unknown.example/file.txt",      "ftp://www.sims.example/pub/",
    "ftp://www.sims.example",              "http://www.sims.example/page.html",   "no scheme",
};

// The files a transfer of those may leave: nobody took them when the client has no target, or the worker was stopped.
void TakeFilesLeft(Side &side)
{
    for (const char *prefix : {"", "before-"}) {
        for (const char *name : {"file.txt", "number.dat", "again", "b.c.zip", "x.bin", "digits.txt", ""}) {
            TakeFile(side, SandboxFile(std::string(prefix) + name));
        }
    }
}

std::string WithoutTheGap(std::string log)
{
    static const std::string kGap = "unlocked: 0 queued, none taken up\n";
    const size_t at = log.find(kGap + "unlocked: 0 queued, no worker\n");
    if (at != std::string::npos) log.erase(at, kGap.size());
    return log;
}

bool Has(const std::string &log, const char *text) { return log.find(text) != std::string::npos; }

} // namespace

// Queues of none to three transfers, worked off by the thread.
DIFF_TEST(FTPWorker_Thread, 0x9985f6)
{
    FTPWorld world;
    const shape::StandIn sleep{0x1b9f95, &cRZThread::SleepMicroseconds, &StandSleep};
    Counts counts;
    uint32_t held = 0, stopped = 0, refused = 0, partial = 0;

    for (const uint32_t seed : fuzz::Seeds(1500)) {
        const std::string log = Compare(ctx, "worker, seed " + std::to_string(seed), [&](Side &side) {
            world.Reset();
            Network net(seed);
            Rng &rng = net.rng;
            const ServerManners manners{Pick(rng, {0u, 0u, 5u, 25u}), Pick(rng, {0u, 0u, 8u, 40u})};
            net.answer = [manners](Network &on, Network::Socket &control, const std::string &command) {
                AnswerFTP(on, control, command, manners);
            };
            net.greeting = Reply(rng, Pick(rng, {"220", "220", "220", "421"}), "ready", manners.odd);
            net.faults = Pick(rng, {0u, 0u, 5u, 40u});
            net.interruptions = Pick(rng, {0u, 0u, 0u, 10u, 60u});
            net.pieceSize = Pick(rng, {0x800u, 0x800u, 0x300u, 40u});
            net.breaksOff = Below(rng, 12) == 0;
            net.file = Letters(rng, net.pieceSize == 40 ? Below(rng, 300) : FileSize(rng));
            if (Below(rng, 12) == 0) gWritesLeft = static_cast<int>(Below(rng, 3));

            SideFTPClient made(side);
            Client *client = made.client;
            ClientTarget target(client, counts);
            client->mRefCount = 2; // the test's and the thread's
            client->mDirectory.mString = SandboxFile("");
            client->mTimeoutSeconds = Pick(rng, {15u, 15u, 2u, 0u});
            if (Below(rng, 10) != 0) client->SetTarget(&target);

            auto *worker = new Worker;
            worker->mClient = client;
            worker->mRunning = true;
            worker->mStop = Below(rng, 40) == 0;
            worker->mAbort = Below(rng, 40) == 0;
            worker->mHoldCount = Below(rng, 8) == 0 ? static_cast<int32_t>(Below(rng, 4)) - 1 : 0;
            client->mWorker = worker;
            net.worker = gHeld = worker;
            for (uint32_t i = Below(rng, 4); i != 0; --i) {
                Transfer transfer;
                transfer.mId = 100 + i;
                transfer.mStartTime = 48 + i;
                transfer.mUserData = i;
                transfer.mUrl.mString = Pick(rng, kUrls);
                switch (Below(rng, 6)) {
                case 0: break; // the client's directory
                case 1: transfer.mFile.mString = SandboxFile("no such directory\\"); break;
                case 2: transfer.mFile.mString = SandboxFile("before-"); break;
                default: transfer.mFile.mString = SandboxFile(""); break;
                }
                client->mQueue.push_back(transfer);
            }
            LoggedLocks::Watch(&client->mLock, [client] {
                std::string text = std::to_string(client->mQueue.size()) + " queued";
                if (client->mWorker == nullptr) return text + ", no worker";
                const Transfer *current = client->mWorker->mCurrent;
                return text + (current != nullptr ? ", at " + std::to_string(current->mId) + " since " + std::to_string(current->mStartTime) : ", none taken up");
            });

            side.Log("ended %u", side.Code<uint32_t(__stdcall *)(void *)>(0x9985f6)(worker));
            net.worker = nullptr;
            LoggedLocks::watched = nullptr;
            side.log = WithoutTheGap(side.log);
            side.Log("client: refs %u worker %d locked %d", client->mRefCount, client->mWorker != nullptr, client->mLock.mBlock->lockCount);
            side.Log("%u still open", static_cast<uint32_t>(net.sockets.size()));
            side.Log("queue: %u", static_cast<uint32_t>(client->mQueue.size()));
            for (const Transfer &transfer : client->mQueue) Dump(side, transfer);
            world.lookups.Dump(side);
            world.lookups.Reset();
            client->SetTarget(nullptr);
            TakeFilesLeft(side);
        });
        held += Has(log, "sleep 1000000");
        stopped += !Has(log, "\nqueue: 0\n");
        refused += Has(log, "file: read or written, failed");
        partial += Has(log, "  takes ");
    }
    for (const uint32_t status : {0u, 1u, 3u, 7u}) {
        const std::string label = "a transfer that ended with status " + std::to_string(status);
        fuzz::RequireOccurred(ctx, label.c_str(), counts.status[status], 50);
    }
    fuzz::RequireOccurred(ctx, "progress told of", counts.progress, 50);
    fuzz::RequireOccurred(ctx, "a worker on hold", held, 20);
    fuzz::RequireOccurred(ctx, "a worker stopped before the queue was empty", stopped, 10);
    fuzz::RequireOccurred(ctx, "a file that cannot be written", refused, 10);
    fuzz::RequireOccurred(ctx, "a command sent in part", partial, 20);
}

// 0x9957f8 and, in it, 0x997f73.
DIFF_TEST(FTPWorker_Complete, 0x9957f8)
{
    FTPWorld world;
    struct Listener : FakeTarget {
        void Received(cIGZMessage2Standard *message) override
        {
            gSide->Log("  %d %u %d", message->GetVoid1() == client, message->GetData2(), message->GetVoid3() == transfer);
        }
        const void *client = nullptr, *transfer = nullptr;
    };
    for (const bool withTarget : {true, false}) {
        for (const uint32_t status : {0u, 1u, 3u, 7u}) {
            Compare(ctx, "complete, status " + std::to_string(status), [&](Side &side) {
                world.Reset();
                SideFTPClient made(side);
                Listener target;
                Transfer transfer;
                target.client = made.client;
                target.transfer = &transfer;
                transfer.mStatus = status;
                if (withTarget) made.client->SetTarget(&target);
                made.Call<void>(0x997f73, &transfer);
                Dump(side, transfer);
                side.Log("%d", made.Call<bool>(0x9957f8, &transfer));
                Dump(side, transfer);
                made.client->SetTarget(nullptr);
            });
        }
    }
}

// 0x994bdc and 0x2144b9. The destructor has no hook, its body being the music manager's stations' too: ours is called directly.
DIFF_TEST(FTPWorker_Transfer, 0x994bdc)
{
    for (const uint32_t size : {0u, 5u, 15u, 16u, 200u}) {
        for (const uint32_t before : {0u, 3u, 40u}) {
            Compare(ctx, "transfer of " + std::to_string(size), [&](Side &side) {
                Rng rng(size);
                Transfer from;
                from.mId = 1;
                from.mStatus = 2;
                from.mUrl.mString = Letters(rng, size);
                from.mFile.mString = Letters(rng, size / 2);
                from.mStartTime = 3;
                from.mProgress = 4;
                from.mUserData = 5;
                Noise<Transfer> memory;
                Transfer *to = ::new (memory.bytes) Transfer;
                to->mUrl.mString = Letters(rng, before);
                to->mFile.mString = Letters(rng, before);
                side.Log("%d", side.Code<Transfer *(__thiscall *)(Transfer *, const Transfer *)>(0x994bdc)(to, &from) == to);
                Dump(side, *to);
                Dump(side, from);
                // The blocks left are counted.
                if (side.ours) to->~Transfer();
                else side.Code<void(__thiscall *)(Transfer *)>(0x2144b9)(to);
            });
        }
    }
}
