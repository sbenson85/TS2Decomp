// The small functions cRZHTTPClient's worker thread is made of (tests/rz_http_worker.cpp runs the thread), and the members of
// cRZHTTPMessage and cRZNetAddress it needs.
//
// Narrowed: 0x9910c7 gets no number that has no header: 0x9910fc compares with a null text then (DEVIATION(ub-fix) in the
// source).
#include "rz_http_worker_fakes.h"

#include "fuzz_helpers.h"

#include "rz/cRZHTTPUrl.h"

#include <string>

namespace {

using namespace wwwfx;

} // namespace

DIFF_TEST(HTTPWorker_FormatRequest, 0x98dd4a)
{
    WorkerWorld world;
    for (const char *method : {"OPTIONS", "GET", "HEAD", "POST", "PUT", "DELETE", "TRACE", "get", "", "NONSENSE"}) {
        for (const char *url : kUrls) {
            for (int variant = 0; variant < 6; ++variant) {
                Compare(ctx, std::string("request ") + method + " " + url, [&](Side &side) {
                    Step step(side, world, 1);
                    cRZHTTPMessage *request = step.transaction.mRequest;
                    request->mMethod.mString = method;
                    request->mUrl.mString = url;
                    request->mHeaderText = "from before";
                    if (variant % 3 != 0) request->mHeaders.emplace_back("Accept", "all of it");
                    if (variant % 3 == 2) {
                        request->mHeaders.emplace_back("HOST", "one");
                        request->mHeaders.emplace_back("Host", "two");
                    }
                    if (variant >= 3) step.made.client->mProxyHost.mString = "proxy.example";
                    side.Log("%d", step.made.Call<bool>(0x98dd4a, request));
                    Dump(side, request);
                });
            }
        }
    }
}

// 0x98f53b (ConnectionKind), 0x98dc78 (CreateStream) and 0x98ef05 (CloseStream).
DIFF_TEST(HTTPWorker_Streams, 0x98dc78)
{
    WorkerWorld world;
    uint32_t made = 0, none = 0;
    for (const char *url : kUrls) {
        for (uint32_t seed = 0; seed < 24; ++seed) {
            const std::string log = Compare(ctx, std::string("stream for ") + url, [&](Side &side) {
                Step step(side, world, seed);
                cRZString text(url);
                cRZURL address(&text);
                side.Log("kind %u", step.made.Call<uint32_t>(0x98f53b, &address));
                step.net.faults = seed < 4 ? 0 : 300;
                world.services.hasManagers = seed != 1;
                auto *stream = reinterpret_cast<cIGZNetStreamSocket *>(1);
                side.Log("made %d", step.made.Call<bool>(0x98dc78, &address, &stream));
                side.Log("stream %d", stream != nullptr);
                world.services.Dump(side);
                step.net.faults = 0;
                step.net.incoming = "left";
                step.made.Call<void>(0x98ef05, stream);
                world.services.Dump(side);
            });
            made += log.find("made 1") != std::string::npos;
            none += log.find("made 0") != std::string::npos;
        }
    }
    fuzz::RequireOccurred(ctx, "a stream made", made, 50);
    fuzz::RequireOccurred(ctx, "no stream", none, 50);
}

DIFF_TEST(HTTPWorker_Complete, 0x98e81c)
{
    WorkerWorld world;
    for (const char *method : {"GET", "POST", "PUT", "HEAD", "get", ""}) {
        for (int variant = 0; variant < 8; ++variant) {
            Compare(ctx, std::string("complete ") + method + " " + std::to_string(variant), [&](Side &side) {
                Step step(side, world, 1);
                if ((variant & 1) != 0) step.made.client->SetTarget(nullptr);
                cRZHTTPMessage *request = step.transaction.mRequest;
                request->mMethod.mString = method;
                request->mOriginalUrl.mString = "http://the.first.example/";
                request->mRedirects = 3;
                request->AddRef();
                const SideMessage response(side);
                if ((variant & 2) != 0) {
                    step.transaction.mResponse = response.Get();
                    response->AddRef(); // the transaction's
                }
                step.transaction.mStatus = (variant & 4) != 0 ? 7 : 0;
                step.made.client->mBodyBytesReceived = 1111;
                step.made.client->mBodyBytesSent = 2222;
                side.Log("%d", step.made.Call<bool>(0x98e81c, &step.transaction));
                side.Log("down %u up %u", step.transaction.mDownloadSize, step.transaction.mUploadSize);
                step.DumpTransaction();
                Dump(side, request);
                Dump(side, response.Get());
            });
        }
    }
}

DIFF_TEST(HTTPWorker_ReportProgress, 0x98ed2a)
{
    WorkerWorld world;
    for (const bool withTarget : {true, false}) {
        for (const int32_t total : {-1, 0, 1, 0x800, 0x801, 1000000, 100000000, 0x7ffffffe, 0x7fffffff}) {
            for (const uint32_t done : {0u, 1u, 0x801u, 99999u, 100000u, 500000u, 999999u, 1000000u, 1000001u, 42949673u,
                                        0x7fffffffu}) {
                for (const uint32_t last : {0u, 9u, 10u, 40u, 41u, 90u, 100u}) {
                    Compare(ctx, "progress " + std::to_string(done) + " of " + std::to_string(total), [&](Side &side) {
                        Step step(side, world, 1);
                        if (!withTarget) step.made.client->SetTarget(nullptr);
                        uint32_t percent = last;
                        step.made.client->mRefCount = 7; // back to 7 in the end
                        side.Log("told %d", step.made.Call<bool>(0x98ed2a, &step.transaction, done, total, &percent));
                        side.Log("last %u refs %u", percent, step.made.client->mRefCount);
                    });
                }
            }
        }
    }
}

DIFF_TEST(HTTPWorker_Notify, 0x991139)
{
    WorkerWorld world;
    for (const bool withTarget : {true, false}) {
        for (const bool withSender : {true, false}) {
            Compare(ctx, "notify", [&](Side &side) {
                Step step(side, world, 1);
                if (!withTarget) step.made.client->SetTarget(nullptr);
                cRZTransferProgress progress{1, 2, 3};
                step.made.client->mRefCount = 7; // back to 7 in the end
                step.made.Call<void>(0x991139, uint32_t{cRZHTTPClient::kMessageProgress},
                                     withSender ? step.made.client : nullptr, static_cast<void *>(&progress), &step.transaction);
                side.Log("refs %u", step.made.client->mRefCount);
            });
        }
    }
}

DIFF_TEST(HTTPWorker_LogSent, 0x99237d)
{
    const World world;
    const WideFunctions files;
    const std::string path = SandboxFile("sent.log");
    uint32_t written = 0;
    for (const bool toFile : {false, true}) {
        for (const uint32_t size : {0u, 1u, 7u, 0xffffffffu}) {
            for (const char *data : {"sent data", "a \0 in it"}) {
                const std::string log = Compare(ctx, "log sent " + std::to_string(size), [&](Side &side) {
                    RemoveFile(path); // what the other side wrote
                    {
                        SideClient made(side);
                        made.client->mLogToFiles = toFile;
                        made.client->mSentLog = new cRZFile(path.c_str());
                        side.Log("opened %d", made.client->mSentLog->Open(2, 3, 1));
                        made.Call<void>(0x99237d, data, size);
                    }
                    side.Text("file", FileText(path));
                });
                written += log.find("\nfile='sent d") != std::string::npos;
            }
        }
    }
    fuzz::RequireOccurred(ctx, "something written to the file", written, 2);
}

DIFF_TEST(HTTPWorker_FormatText, 0x98e416)
{
    for (const uint32_t length : {0u, 1u, 15u, 16u, 0x3feu, 0x3ffu, 0x400u, 0x401u, 0x1000u}) {
        Compare(ctx, "format " + std::to_string(length), [&](Side &side) {
            const std::string argument(length, 'x');
            std::string text = "from before, and not a short one";
            const auto format = side.Code<int(__cdecl *)(std::string *, const char *, ...)>(0x98e416);
            side.Log("%d", format(&text, "%s", argument.c_str()));
            side.Text("text", text);
            side.Log("%d", format(&text, ":%u and %d", 0xffffffffu, -5));
            side.Text("text", text);
        });
    }
}

// 0x98f107 (GetVersion) and 0x98f396 (GetStatusCode).
DIFF_TEST(HTTPMessage_VersionAndCode, 0x98f107)
{
    using GetVersion = bool(__thiscall *)(cRZHTTPMessage *, int32_t *, int32_t *);
    using GetStatusCode = uint32_t(__thiscall *)(cRZHTTPMessage *);
    const std::string lines[] = {
        "HTTP/1.1 200 OK", "HTTP/1.0 404",  "HTTP/0.9 1",    "HTTP/9.8 007 x", "HTTP/1.1",     "HTTP/1.",
        "HTTP/a.b 300",    "http/1.1 200",  "HTTP",          "",               "ICY 200 OK",   "HTTP/12.3 200",
        "HTTP/1.1 -5",     "HTTP/1.1 abc",  "HTTP/1.1  \t 201\t", "XTTP/1.1 200", "HTTP:1:1 200", "HTTP/:./ 5",
        "HTTP/1.1 " + std::string(0x180 - 10, '7'), "HTTP/1.1 " + std::string(0x180 - 9, '7'), std::string(0x180, 'x') + " 200",
    };
    for (const std::string &line : lines) {
        for (const bool isKept : {false, true}) {
            Compare(ctx, "first line '" + line.substr(0, 40) + "'", [&](Side &side) {
                const SideMessage made(side);
                cRZHTTPMessage &message = *made;
                message.mHeaders.emplace_back(line, "");
                message.mHeaders.emplace_back("HTTP/7.7 777", "");
                if (isKept) message.mMajorVersion = 5;
                const auto show = [&] {
                    int32_t major = 33, minor = 44;
                    side.Log("%d", side.Code<GetVersion>(0x98f107)(&message, &major, &minor));
                    side.Log("%d.%d kept %d.%d", major, minor, message.mMajorVersion, message.mMinorVersion);
                    side.Log("code %u", side.Code<GetStatusCode>(0x98f396)(&message));
                };
                show();
                message.mHeaders.clear();
                show();
                message.mMajorVersion = -1;
                show();
            });
        }
    }
}

DIFF_TEST(HTTPMessage_RemoveHeader, 0x9910c7)
{
    using RemoveHeader = bool(__thiscall *)(cRZHTTPMessage *, uint32_t, int32_t);
    for (const uint32_t header : {1u, uint32_t{rzhttp::kHeaderHost}, uint32_t{rzhttp::kHeaderLocation}, uint32_t{rzhttp::kLastHeader}}) {
        for (const int32_t index : {-1, 0, 1, 2, 3}) {
            Compare(ctx, "remove header " + std::to_string(header) + " " + std::to_string(index), [&](Side &side) {
                const SideMessage made(side);
                cRZHTTPMessage &message = *made;
                for (const char *name : {"Accept", "Host", "location", "HOST", "Hos", "host", "Hosts", "Location"}) {
                    message.mHeaders.emplace_back(name, "value " + std::to_string(message.mHeaders.size()));
                }
                side.Log("%d", side.Code<RemoveHeader>(0x9910c7)(&message, header, index));
                Dump(side, &message);
                message.mHeaders.clear();
                side.Log("%d", side.Code<RemoveHeader>(0x9910c7)(&message, header, index));
            });
        }
    }
}

// 0x998ba6 (IsAddress), 0x998b21 (ParseAddress), 0x998bf5 (SetAddressText) and 0x998bed (SetHostName).
DIFF_TEST(HTTPWorker_NetAddressText, 0x998b21)
{
    const LookupImports imports;
    for (const char *text : {"1.2.3.4", "10.0.0.7", "255.255.255.255", "0", "1", "168430090", "4294967295", "", "www.sims.example",
                             "1.2.3", "1.x", "12a", "0x7f.1", "1.2.3.4.5", "999.1.1.1", ".", " 1.2.3.4"}) {
        Compare(ctx, std::string("address '") + text + "'", [&](Side &side) {
            side.Log("is one %d", side.Code<bool(__cdecl *)(const char *)>(0x998ba6)(text));
            side.Log("%08x", side.Code<uint32_t(__cdecl *)(const char *)>(0x998b21)(text));
            cRZNetAddress address(0x1234, 0x55667788);
            address.mPadding[0] = address.mPadding[1] = 9;
            address.mHostName.mString = "a name from before";
            const auto show = [&] {
                side.Log("%u %u %08x %u %u", address.mFamily, address.mPort, address.mAddress, address.mPadding[0],
                         address.mPadding[1]);
                side.Text("name", address.mHostName);
            };
            side.Code<void(__thiscall *)(cRZNetAddress *, const char *)>(0x998bf5)(&address, text);
            show();
            side.Code<void(__thiscall *)(cRZNetAddress *, const char *)>(0x998bed)(&address, text);
            show();
        });
    }
}
