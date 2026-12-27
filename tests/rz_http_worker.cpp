// cRZHTTPClient's worker thread (rz/cRZHTTPClientWorker.cpp): whole runs through its routine 0x99134b against a made-up
// server (rz_http_worker_fakes.h), then its steps one by one. The routine is called here, on the test's thread; what other
// threads would do meanwhile, the fakes do. tests/rz_http_worker_parts.cpp has the small functions the worker needs.
//
// Narrowed, for what the original reads or writes outside its data (DEVIATION(ub-fix) in the source) or never ends:
// 0x990380 gets no negative Content-Length: 0x990901 takes that many characters too many as the next answer.
// 0x990380 gets no chunk of 2 GB or more: 0x99052a makes it a negative number of bytes to receive.
// 0x99159e gets no request that has its header text already: only 0x99172b, for one without, sets the method it goes by.
// 0x99159e gets sockets whose buffers hold at least 1 byte: at 0, with every size refused, the loop at 0x991921 never ends.
#include "rz_http_worker_fakes.h"

#include "fuzz_helpers.h"

#include <cctype>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace wwwfx;

std::string Letters(Rng &rng, uint32_t size)
{
    std::string text(size, ' ');
    uint32_t value = rng();
    for (char &c : text) c = static_cast<char>('a' + (value = value * 69069 + 1) % 26);
    return text;
}

std::string Number(uint32_t value, const char *format)
{
    char text[16];
    std::snprintf(text, sizeof text, format, value);
    return text;
}

uint32_t BodySize(Rng &rng)
{
    switch (Below(rng, 12)) {
    case 0: return 0;
    case 1: return 0x3ff + Below(rng, 3);
    case 2: return 0x800 + Below(rng, 0x1000);
    case 3: return 0x3fff + Below(rng, 4); // up to 0x4000 stays in memory
    case 4: return 0x4001 + Below(rng, 0x4000);
    default: return 1 + Below(rng, 60);
    }
}

std::string Chunked(Rng &rng, uint32_t size)
{
    std::string text;
    while (size != 0) {
        const uint32_t piece = (std::min)(1 + Below(rng, Below(rng, 3) == 0 ? 20 : size), size);
        text += Number(piece, Pick(rng, {"%x", "%X"}));
        if (Below(rng, 4) == 0) text += Pick(rng, {";name=value", " ", ";"});
        text += "\r\n" + Letters(rng, piece) + "\r\n";
        size -= piece;
    }
    if (Below(rng, 12) == 0) return text + Pick(rng, {"no number\r\n", "\r\n", "-5\r\n", "7ffffffd\r\nnot that much"});
    text += Pick(rng, {"0", "000", "0;last"});
    text += "\r\n";
    if (Below(rng, 4) == 0) text += "Trailer: value\r\n";
    return text + "\r\n";
}

// A server that answers everything, more or less as HTTP has it.
void AnswerSomething(Network &net)
{
    static const char *const kCodes[] = {
        "200 OK",      "200 OK",    "200 OK",    "200 OK",        "201 Created",  "204 No Content", "299 Fine",
        "300 Choices", "301 Moved", "302 Found", "303 See Other", "304 The same", "307 Temporary",  "400 Bad",
        "401 Who?",    "404 None",  "500 Error", "199 Something", "100 Continue", "abc",            "",
    };
    static const char *const kVersions[] = {"HTTP/1.1", "HTTP/1.1", "HTTP/1.1", "HTTP/1.1", "HTTP/1.0",
                                            "HTTP/2.0", "HTTP/0.9", "HTTP/x.y", "ICY"};
    static const char *const kLocations[] = {
        "/other/page.html", "page.html", "http://other.example/there?a=b", "https://www.sims.example/", "http://nobody.example/",
        "", "http://www.sims.example:8080/x.html"};
    Rng &rng = net.rng;
    const auto field = [&](const char *name, const std::string &value) {
        std::string shown = name;
        if (Below(rng, 4) == 0) {
            for (char &c : shown) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        }
        net.incoming += shown + ": " + value + "\r\n";
    };
    net.incoming += std::string(Pick(rng, kVersions)) + " " + Pick(rng, kCodes) + "\r\n";
    if (Below(rng, 2) == 0) field("Content-Type", "text/html");
    if (Below(rng, 2) == 0) field("Location", Pick(rng, kLocations));
    if (Below(rng, 3) == 0) field("Connection", Pick(rng, {"close", "keep-alive", "close, or not", "Close"}));

    const uint32_t size = BodySize(rng);
    switch (Below(rng, 8)) {
    case 0: // until the connection closes
        net.incoming += "\r\n" + Letters(rng, size);
        net.closing = Below(rng, 8) != 0;
        break;
    case 1:
    case 2:
        field("Transfer-Encoding", Pick(rng, {"chunked", "chunked", "chunked", "identity"}));
        if (Below(rng, 5) == 0) field("Content-Length", Number(size, "%u"));
        net.incoming += "\r\n" + Chunked(rng, size);
        break;
    default:
        field("Content-Length", Number(size, "%u"));
        net.incoming += "\r\n" + Letters(rng, size);
        if (Below(rng, 8) == 0) net.incoming.resize(net.incoming.size() - Below(rng, size + 1)); // not all of it
        if (Below(rng, 8) == 0) net.incoming += "and more";
        break;
    }
    if (Below(rng, 12) == 0) net.closing = true;
}

// One that has every page, and keeps its connections.
void AnswerWell(Network &net)
{
    Rng &rng = net.rng;
    const uint32_t size = BodySize(rng);
    net.incoming = "HTTP/1.1 200 OK\r\n";
    if (Below(rng, 2) == 0) net.incoming += "Content-Length: " + Number(size, "%u") + "\r\n\r\n" + Letters(rng, size);
    else net.incoming += "Transfer-Encoding: chunked\r\n\r\n" + Chunked(rng, size);
}

void FillRequest(Rng &rng, cRZHTTPMessage *request, bool isPlain)
{
    static const char *const kMethods[] = {"GET",  "GET", "GET",     "GET",    "HEAD",    "POST",
                                           "POST", "PUT", "OPTIONS", "DELETE", "NONSENSE"};
    request->mMethod.mString = isPlain ? Pick(rng, {"GET", "POST"}) : Pick(rng, kMethods);
    request->mUrl.mString = isPlain ? kUrls[Below(rng, 5)] : Pick(rng, kUrls);
    if (Below(rng, 3) == 0) request->mHeaders.emplace_back("Accept", "text/html");
    if (Below(rng, 4) == 0) request->mHeaders.emplace_back("host", "a host of its own");
    if (Below(rng, 5) == 0) {
        request->mHeaders.emplace_back("Location", Pick(rng, {"http://other.example/posted", "relative"}));
    }
    if (request->mMethod.mString[0] == 'P') request->mBody = Letters(rng, BodySize(rng));
}

// The worker's SleepMicroseconds: while it is held.
cRZHTTPWorker *gHeld;
void __cdecl StandSleep(uint32_t microseconds)
{
    const difftest::NotCounted bookkeeping;
    gSide->Log("sleep %u, locked %d", microseconds, LoggedLocks::Held());
    --gHeld->mHoldCount;
}

bool Has(const std::string &log, const char *text) { return log.find(text) != std::string::npos; }
uint32_t Count(const std::string &log, const char *text)
{
    uint32_t count = 0;
    for (size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) ++count;
    return count;
}

} // namespace

// Queues of none to four requests, worked through by the thread.
DIFF_TEST(HTTPWorker_Thread, 0x99134b)
{
    WorkerWorld world;
    const shape::StandIn sleep{0x1b9f95, &cRZThread::SleepMicroseconds, &StandSleep};
    ClientTarget::ForgetCounts();
    uint32_t stopped = 0, held = 0, proxied = 0, kept = 0;

    for (const uint32_t seed : fuzz::Seeds(2000)) {
        const std::string log = Compare(ctx, "worker, seed " + std::to_string(seed), [&](Side &side) {
            world.Reset();
            {
                Network net(seed);
                Rng &rng = net.rng;
                net.answer = &AnswerSomething;
                net.faults = Pick(rng, {0u, 0u, 5u, 50u, 200u});
                net.interruptions = Pick(rng, {0u, 0u, 0u, 10u, 60u});
                net.pieceSize = Pick(rng, {0x400u, 0x400u, 0x4000u, 100u});
                world.services.hasManagers = Below(rng, 40) != 0;

                ClientTarget target;
                SideClient made(side);
                cRZHTTPClient *client = made.client;
                target.mClient = client;
                client->mRefCount = 2; // the test's and the worker's
                client->mTempDirectory.mString = SandboxFile("");
                client->mTempExtension.mString = ".cache";
                client->mTimeoutSeconds = Pick(rng, {15u, 15u, 60u, 2u, 0u});
                if (Below(rng, 10) != 0) client->SetTarget(&target);
                if (Below(rng, 6) == 0) client->mProxyHost.mString = "proxy.example";

                auto *worker = new cRZHTTPWorker;
                worker->mClient = client;
                worker->mRunning = true;
                worker->mStop = Below(rng, 40) == 0;
                worker->mHoldCount = Below(rng, 8) == 0 ? static_cast<int32_t>(Below(rng, 4)) - 1 : 0;
                client->mWorker = worker;
                net.worker = gHeld = worker;

                std::vector<std::unique_ptr<SideMessage>> requests;
                const bool isPlain = Below(rng, 3) == 0;
                if (isPlain) net.answer = &AnswerWell;
                for (uint32_t i = Below(rng, 5); i != 0; --i) {
                    cRZHTTPTransaction transaction;
                    transaction.mId = 100 + i;
                    transaction.mUserData = &target;
                    requests.push_back(std::make_unique<SideMessage>(side));
                    transaction.mRequest = requests.back()->Get();
                    transaction.mRequest->AddRef(); // the queue's
                    FillRequest(rng, transaction.mRequest, isPlain);
                    client->mQueue.push_back(transaction);
                }
                WatchLock(client);
                LoggedLocks::others = [&net, client] {
                    if (client->mWorker != nullptr && net.interruptions != 0 && Below(net.rng, 6) == 0) net.Interrupt();
                };
                side.Log("ended %u", side.Code<uint32_t(__stdcall *)(void *)>(0x99134b)(worker));
                net.worker = nullptr;
                LoggedLocks::others = nullptr;
                LoggedLocks::watched = nullptr;

                made.Dump();
                world.lookups.Dump(side);
                world.lookups.Reset();
                world.services.Dump(side);
                made.ReleaseQueue();
                for (const auto &request : requests) Dump(side, request->Get());
            }
            side.Log("cache files left %u", RemoveCacheFiles(SandboxFile("")));
        });
        stopped += !Has(log, "\nqueue: 0\n");
        held += Has(log, "sleep 1000000");
        proxied += Has(log, " http://www.sims");
        kept += Count(log, "well 1") > Count(log, "socket.Open ");
    }
    for (const uint32_t status : {0u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u}) {
        const std::string label = "a request that ended with status " + std::to_string(status);
        fuzz::RequireOccurred(ctx, label.c_str(), ClientTarget::statusCount[status], 10);
    }
    fuzz::RequireOccurred(ctx, "a redirection followed", ClientTarget::redirected, 8);
    fuzz::RequireOccurred(ctx, "a request tried again", ClientTarget::retried, 20);
    fuzz::RequireOccurred(ctx, "progress told of", ClientTarget::progressCount, 100);
    fuzz::RequireOccurred(ctx, "a body in a file", ClientTarget::files, 20);
    fuzz::RequireOccurred(ctx, "a worker stopped before the queue was empty", stopped, 10);
    fuzz::RequireOccurred(ctx, "a worker on hold", held, 20);
    fuzz::RequireOccurred(ctx, "a request line for a proxy", proxied, 20);
    fuzz::RequireOccurred(ctx, "a connection used again", kept, 50);
}

DIFF_TEST(HTTPWorker_ReadHeaders, 0x990e09)
{
    WorkerWorld world;
    uint32_t passedOver = 0, failed = 0, whole = 0;
    for (const uint32_t seed : fuzz::Seeds(1200)) {
        const std::string log = Compare(ctx, "headers, seed " + std::to_string(seed), [&](Side &side) {
            Rng rng(seed ^ 0x5a5a5a5a);
            Step step(side, world, seed, Below(rng, 4) == 0);
            step.net.faults = Pick(rng, {0u, 0u, 20u});
            step.net.interruptions = Pick(rng, {0u, 0u, 20u});
            step.net.pieceSize = Pick(rng, {3u, 40u, 0x400u});
            step.made.client->mTimeoutSeconds = Pick(rng, {15u, 3u});
            std::string text;
            for (uint32_t i = Below(rng, 3); i != 0; --i) {
                text += Pick(rng, {"HTTP/1.1 100 Continue\r\n\r\n", "HTTP/1.1 199 x\r\nA: b\r\n\r\n", "HTTP/1.1 102 y\r\n\r\n"});
            }
            text += Pick(rng, {"HTTP/1.1 200 OK\r\nServer: x\r\n\r\nthe body", "HTTP/1.0 404 No\r\n\r\n", "nonsense\r\n\r\n",
                               "HTTP/1.1 200 OK\r\nno end\r\n", "\r\n\r\n", "HTTP/1.1 0 zero\r\n\r\nx",
                               "HTTP/1.1 99 low\r\n\r\n"});
            const SideMessage message(side);
            cRZHTTPMessage &response = *message;
            const auto length = static_cast<uint32_t>(text.size());
            const uint32_t already = Below(rng, 3) == 0 ? Below(rng, length + 1) : 0;
            response.mHeaderText = text.substr(0, already);
            step.net.incoming = text.substr(already);
            step.net.closing = Below(rng, 2) == 0;
            step.worker.mAbort = Below(rng, 30) == 0;
            step.worker.mStop = Below(rng, 30) == 0;
            const bool skip = Below(rng, 2) == 0;
            const auto code = step.made.Call<uint32_t>(0x990e09, &step.worker, &response, &step.transaction, skip);
            side.Log("code %u, skipping %d", code, skip);
            step.DumpTransaction();
            Dump(side, &response);
            side.Log("%u received, still on its way: %u", step.made.client->mBytesReceived,
                     static_cast<uint32_t>(step.net.incoming.size()));
        });
        passedOver += Has(log, ", skipping 1") && Has(log, "name='HTTP/1.1 1") &&
                      Has(log, "name='HTTP/1.1 200");
        failed += Has(log, "code 0,");
        whole += Has(log, "code 200,");
    }
    fuzz::RequireOccurred(ctx, "a header that was only information", passedOver, 20);
    fuzz::RequireOccurred(ctx, "no header", failed, 20);
    fuzz::RequireOccurred(ctx, "a header", whole, 20);
}

DIFF_TEST(HTTPWorker_ReadBody, 0x990380)
{
    WorkerWorld world;
    uint32_t files = 0, failed = 0, excess = 0;
    for (const uint32_t seed : fuzz::Seeds(1500)) {
        const std::string log = Compare(ctx, "body, seed " + std::to_string(seed), [&](Side &side) {
            {
                Rng rng(seed ^ 0x5a5a5a5a);
                Step step(side, world, seed, Below(rng, 4) == 0);
                step.net.faults = Pick(rng, {0u, 0u, 0u, 5u, 30u});
                step.net.interruptions = Pick(rng, {0u, 0u, 0u, 20u});
                step.net.pieceSize = Pick(rng, {7u, 0x400u, 0x400u});
                step.made.client->mTimeoutSeconds = Pick(rng, {60u, 3u});
                // The extension for the file is the URL's; there may be no such directory.
                step.transaction.mRequest->mUrl.mString =
                    Pick(rng, {"http://www.sims.example/a/b.jpg", "http://www.sims.example/", "http://x/a.b.c?d.e"});
                // 0x98f440 tries 0x2000 names then, so not often.
                if (Below(rng, 100) == 0) step.made.client->mTempDirectory.mString = SandboxFile("no such directory\\");

                const uint32_t size = step.net.pieceSize == 7 ? Below(rng, 100) : BodySize(rng);
                const bool chunked = Below(rng, 2) == 0;
                std::string text = chunked ? Chunked(rng, size) : Letters(rng, size);
                auto length = static_cast<int32_t>(size);
                if (chunked && Below(rng, 2) == 0) length = 0;
                else if (!chunked && Below(rng, 4) == 0) length = cRZHTTPClient::kUntilClosed;
                else if (!chunked && Below(rng, 4) == 0) length = static_cast<int32_t>(Below(rng, size + 1));
                if (Below(rng, 8) == 0) text.resize(Below(rng, static_cast<uint32_t>(text.size()) + 1));
                if (Below(rng, 4) == 0) text += "the next answer";

                const SideMessage message(side);
                cRZHTTPMessage &response = *message;
                const uint32_t most = (std::min)(static_cast<uint32_t>(text.size()), 0x7ffu);
                const uint32_t already = Below(rng, 2) == 0 ? Below(rng, most + 1) : 0;
                response.mBody = text.substr(0, already);
                step.net.incoming = text.substr(already);
                step.net.closing = length == cRZHTTPClient::kUntilClosed || Below(rng, 2) == 0;
                std::string rest = "from before";
                step.worker.mAbort = Below(rng, 60) == 0;
                side.Log("size %u", step.made.Call<uint32_t>(0x990380, &step.worker, &response, &rest, &step.transaction, length,
                                                             chunked));
                step.DumpTransaction();
                Dump(side, &response);
                if (response.mBodyIsFile) side.Text("file", FileText(response.mBody));
                side.Text("excess", rest);
                side.Log("%u received, %u of the body", step.made.client->mBytesReceived, step.made.client->mBodyBytesReceived);
            }
            side.Log("cache files left %u", RemoveCacheFiles(SandboxFile("")));
        });
        files += Has(log, "\nfile=");
        failed += Has(log, "\nsize 0\n");
        excess += !Has(log, "\nexcess=''");
    }
    fuzz::RequireOccurred(ctx, "a body in a file", files, 25);
    fuzz::RequireOccurred(ctx, "a body that failed", failed, 25);
    fuzz::RequireOccurred(ctx, "more than the body", excess, 25);
}

// A body's file that cannot be written: right away, or once it is there.
DIFF_TEST(HTTPWorker_BodyFileFails, 0x990380)
{
    WorkerWorld world;
    uint32_t refused = 0;
    for (const bool chunked : {false, true}) {
        for (const uint32_t size : {0x4001u, 0x4400u, 0x5000u}) {
            for (const int after : {0, 1, 2}) {
                const std::string log = Compare(ctx, "no room for the body, " + std::to_string(size), [&](Side &side) {
                    {
                        Step step(side, world, size);
                        const RefusedWrites writes(after);
                        std::string text = Letters(step.net.rng, size);
                        if (chunked) text = Number(size, "%x") + "\r\n" + text + "\r\n0\r\n\r\n";
                        step.net.incoming = text;
                        const SideMessage message(side);
                        cRZHTTPMessage &response = *message;
                        std::string rest;
                        const auto length = static_cast<int32_t>(size);
                        side.Log("size %u", step.made.Call<uint32_t>(0x990380, &step.worker, &response, &rest, &step.transaction,
                                                                     length, chunked));
                        step.DumpTransaction();
                        side.Log("in a file %d", response.mBodyIsFile);
                        side.Text("body", response.mBody);
                    }
                    side.Log("cache files left %u", RemoveCacheFiles(SandboxFile("")));
                });
                refused += Has(log, "file: read or written, failed");
            }
        }
    }
    fuzz::RequireOccurred(ctx, "a write that failed", refused, 12);
}

DIFF_TEST(HTTPWorker_HandleAnswer, 0x98e903)
{
    WorkerWorld world;
    uint32_t requeued = 0;
    for (const char *location : {"", "/moved.html", "page", "http://other.example/x"}) {
        for (uint32_t method = 0; method <= 11; ++method) {
            for (const uint32_t code : {0u, 199u, 200u, 299u, 300u, 301u, 303u, 304u, 400u, 401u, 402u, 500u}) {
                for (const uint32_t redirects : {0u, 1u, 4u, 5u}) {
                    const std::string what = "answer " + std::to_string(code) + " to method " + std::to_string(method);
                    const std::string log = Compare(ctx, what, [&](Side &side) {
                        Step step(side, world, 1);
                        const SideMessage response(side);
                        step.transaction.mResponse = response.Get();
                        cRZHTTPMessage *request = step.transaction.mRequest;
                        request->mRedirects = redirects;
                        request->mHeaderText = "GET ...";
                        request->mOriginalUrl.mString = "the first";
                        if (*location != '\0') {
                            response->mHeaders.emplace_back("location", location);
                            if (redirects == 1) request->mHeaders.emplace_back("Location", "http://posted.example/");
                        }
                        std::string rest = "rest";
                        step.transaction.mProgress = 40;
                        side.Log("result %u", step.made.Call<uint32_t>(0x98e903, &step.worker, &step.transaction, method, code,
                                                                       &rest, true));
                        step.DumpTransaction();
                        side.Text("rest", rest);
                        step.made.Dump();
                        Dump(side, request);
                        step.made.client->mQueue.clear(); // its messages are not counted for the queue
                    });
                    requeued += Has(log, "result 1");
                }
            }
        }
    }
    fuzz::RequireOccurred(ctx, "a redirection followed", requeued, 50);
}
