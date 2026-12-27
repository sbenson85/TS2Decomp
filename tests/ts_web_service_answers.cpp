// cTSWebService, second part: the site's answers, the errors, uploads and forms, the element about this installation, the
// request record, the file list, the service getters and the `autoPatch` cheat. The world around the service is in
// ts_web_service_fakes.h: no thread is started and nothing reaches the network.
//
// Narrowings:
//  - 0x1d0a5b (the cheat's description): that there is one and that the help gives it, not its words: 0x1d0a5b loads the
//    game's own sentence and returns at 0x1d0a60; ours is another one (DEVIATION(prose)).
//  - 0x1cd7bd (SaveBody), and 0x1cc988 and 0x1cc6ca, which lead to it: no answer with an empty body for a request that
//    saves it. There is no file to read then (0x1cd831 makes none), the read at 0x1cd84f fails, and the original writes
//    (0x1cd884) and frees (0x1cd897) a block nobody made; ours saves nothing (DEVIATION(ub-fix)).
//  - 0x1cbfb6 (AddFilePart) and 0x1d01a7 (SubmitUpload): the files that are there can be read. The original goes on with
//    whatever a failed read left (0x1cbfd2, 0x1d0322); ours leaves the part out, or reports a bad file
//    (DEVIATION(ub-fix)).
// WebService_FailedReads runs ours alone on these reads.
#include "command_parser.h"
#include "ts_web_service_fakes.h"

#include "gz/cArguments.h"
#include "gz/cGZXmlWriter.h"
#include "ts/cCheckForPatchCheat.h"

#include <optional>
#include <random>
#include <string>
#include <vector>

extern "C" const OwnedVTable ts2_cCheckForPatchCheat_vftable;
#pragma comment(linker, "/alternatename:_ts2_cCheckForPatchCheat_vftable=??_7cCheckForPatchCheat@@6B@")

namespace {

using namespace webfx;
using List = cTSWebService::cCheckIfFilesExistOnServerList;

const vtpair::Entry kVtPairs[] = {
    {"cTSWebService::cCheckIfFilesExistOnServerList", List::kVTable, &List::OwnVTable},
    {"cCheckForPatchCheat", cCheckForPatchCheat::kVTable, []() -> const void * { return &ts2_cCheckForPatchCheat_vftable; }},
};
REGISTER_VT_PAIRS(kVtPairs);

// A list of files as CheckIfFilesExist makes it, with one reference.
List *MakeList(std::initializer_list<const char *> names)
{
    auto *list = new List;
    list->AddRef();
    for (const char *name : names) {
        auto *text = new cRZString(name);
        text->AddRef();
        list->mEntries.push_back(new List::Entry(text, false));
    }
    return list;
}

// ---- the answers ----

// Covers 0x1cc6ca 0x1cc988 0x1cc829 0x1cd7bd 0x1cdd48 0x1cc33d
DIFF_TEST(WebService_Answers, 0x1cc6ca)
{
    Services world;
    const Threads threads;
    const std::string file = SandboxFile("web\\answer.txt");
    const std::vector<Made::Answer> answers = {{0, "0", "OK", nullptr, "1,0,1", true, 50, 60}, {0, "0", "OK", "another session", "1"},
                                               {0, "0", "OK", nullptr, ""},                    {0, "0", "OK", nullptr, "0,1,0,1,1", true, 5, 0},
                                               {0, "17", "no", nullptr, "x", true, 5, 6},      {0, "6099", "the site's text", "s", "sorry"},
                                               {0, nullptr, "OK", nullptr, "1"},               {0, "0", nullptr, nullptr, "1", true, 0, 9},
                                               {0, "0", "OK", nullptr, "1,0", false},          {2, "0", "OK", nullptr, "1"},
                                               {8, "0", "OK", nullptr, "", false},             {0, "0", "OK", nullptr, std::string(5000, 'x'), true, 7, 7}};
    for (const uint32_t kind : {0x0d462773u, 0x0c841d2fu, 0x0c903126u, 0x0cd8935cu, 0x0c8c0b77u, 0x0e023833u, 0x0bfc574cu, 0x99u}) {
        for (size_t at = 0; at < answers.size(); ++at) {
            for (int i = 0; i < 8; ++i) {
                if (answers[at].body.empty() && (i & 4) == 0 && (kind == 0x0d462773 || kind == 0x0cd8935c || kind == 0x0c903126)) continue; // see Narrowings
                char what[80];
                std::snprintf(what, sizeof what, "answer %u to %08x, case %d", static_cast<uint32_t>(at), kind, i);
                BothTables(ctx, what, [&](Side &side, Tables tables) {
                    RemoveFile(file);
                    Made made(side, world, tables);
                    made.Start();
                    made.LogIn();
                    if ((i & 1) != 0) made.service->mProgressWindow = reinterpret_cast<cIGZUnknown *>(0x77);
                    if ((i & 2) != 0) {
                        made.service->mSession.mString.clear();
                        made.service->mErrorCode = 4;
                    }
                    // A request of any kind, made as the keywords' is; a second one stays.
                    const cRZString path((i & 4) != 0 ? std::string() : file);
                    made.web->RequestAlbumKeywords(&path);
                    made.web->RequestAlbumKeywords(&path);
                    if ((i & 2) != 0) made.service->mErrorCode = 4;
                    auto *request = static_cast<cTSWebService::Request *>(made.service->mClient->mQueue.front().mUserData);
                    request->mKind = kind;
                    List *files = nullptr;
                    if (kind == 0x0c8c0b77 && (i & 4) == 0) {
                        files = MakeList({"a", "b", "c", "d"});
                        files->AddRef(); // the test's
                        request->mFiles = files;
                    }
                    made.Finish(answers[at]);
                    made.DumpAll();
                    side.Text("file", FileText(file));
                    if (files != nullptr) {
                        side.Log("list: %u references", files->mRefCount);
                        for (const List::Entry *entry : files->mEntries) side.Log("  %d", entry->second);
                        files->mRefCount = 1;
                        files->ReleaseWithEntries();
                    }
                });
            }
        }
    }
    RemoveFile(file);
}

// Covers 0x1cd7bd
DIFF_TEST(WebService_SaveBody, 0x1cd7bd)
{
    Services world;
    const Threads threads;
    const std::string file = SandboxFile("web\\saved.txt"), source = SandboxFile("web\\body.txt");
    const auto save = [&](Side &side, Tables tables, const std::string &body, bool inFile, const cTSWebService::Request *request) {
        RemoveFile(file);
        Made made(side, world, tables);
        made.Start();
        cRZHTTPMessage *response = made.Response({0, "0", "OK", nullptr, body});
        if (inFile) {
            MakeFile(source, body);
            response->mBody = source;
            response->mBodyIsFile = true;
        }
        side.Log("%d", side.Code<bool(__thiscall *)(cTSWebService *, void *, const void *)>(0x1cd7bd)(made.service, response, request));
        side.Log("in a file %d", response->mBodyIsFile);
        side.Text("saved", FileText(file));
        made.DumpAll();
        made.ReleaseMessage(response);
    };
    const cTSWebService::Request request(1, cRZString(file)), nowhere(1, cRZString());
    for (const std::string &body : {std::string("a body"), std::string("a\0b", 3), std::string(40000, 'b')}) {
        for (const bool inFile : {false, true}) {
            for (const auto *to : {&request, &nowhere, static_cast<const cTSWebService::Request *>(nullptr)}) {
                BothTables(ctx, "save " + std::to_string(body.size()), [&](Side &side, Tables tables) { save(side, tables, body, inFile, to); });
            }
        }
    }
    RemoveFile(file);
    RemoveFile(source);
}

// Covers 0x1cdd48
DIFF_TEST(WebService_CheckHeaders, 0x1cdd48)
{
    Services world;
    const Threads threads;
    std::mt19937 rng(5);
    const char *const names[] = {"X-MaxisStatusCode", "X-MaxisStatusMessage", "X-MaxisSession", "x-maxissession", "X-MaxisStatus", ""};
    const char *const values[] = {"0", "", "00", "5", "102", "-1", "abc", "6050", "new", "session"};
    for (int i = 0; i < 300; ++i) {
        std::vector<rzhttp::HeaderField> headers;
        for (uint32_t n = Below(rng, 7); n-- > 0;) {
            const char *name = Pick(rng, names);
            headers.emplace_back(name, Pick(rng, values));
        }
        const bool session = Below(rng, 3) != 0;
        Compare(ctx, "headers " + std::to_string(i), [&](Side &side) {
            Made made(side, world);
            made.Start();
            if (session) made.service->mSession.mString = "session";
            cRZHTTPMessage *response = made.Response({0, nullptr, nullptr});
            response->mHeaders.insert(response->mHeaders.end(), headers.begin(), headers.end());
            side.Log("%d", side.Code<bool(__thiscall *)(cTSWebService *, void *)>(0x1cdd48)(made.service, response));
            made.DumpAll();
            made.ReleaseMessage(response);
        });
    }
}

// Covers 0x1cc33d
DIFF_TEST(WebService_PostResult, 0x1cc33d)
{
    Services world;
    const Threads threads;
    Compare(ctx, "post", [&](Side &side) {
        Made made(side, world);
        made.service->mErrorCode = 21;
        for (const uint32_t id : {0u, 77u}) {
            side.Code<void(__thiscall *)(cTSWebService *, uint32_t, uint32_t)>(0x1cc33d)(made.service, 0x12340000 + id, id);
        }
    });
}

// Covers 0x1cd940
DIFF_TEST(WebService_Errors, 0x1cd940)
{
    Services world;
    const Threads threads;
    std::vector<uint32_t> codes = {0x65, 0x66, 0x67, 0x68, 0x86, 0x87, 0x88, 5999, 6098, 6099, 6100, 6102, 6103, 6135, 0x7fffffff, 0xffffffff};
    for (uint32_t code = 0; code < 0x30; ++code) {
        codes.push_back(code);
        codes.push_back(6000 + code);
    }
    for (const uint32_t code : codes) {
        Compare(ctx, "error " + std::to_string(code), [&](Side &side) {
            Made made(side, world);
            made.service->mTransactionId.mString = "123";
            made.service->mResponseText.mString = "the site's words";
            made.service->mErrorText.mString = "before";
            side.Code<void(__thiscall *)(cTSWebService *, uint32_t)>(0x1cd940)(made.service, code);
            made.DumpAll();
        });
    }
}

// ---- uploads and forms ----

// Covers 0x1d01a7 0x1cbfb6 0x1cc051 0x1cbf83 0x1cc122 0x1cd423
DIFF_TEST(WebService_Upload, 0x1d01a7)
{
    Services world;
    const Threads threads;
    const std::string xml = SandboxFile("web\\meta.xml"), first = SandboxFile("web\\first.package"), second = SandboxFile("web\\second");
    const std::string missing = SandboxFile("web\\missing");
    MakeFile(first, std::string("one\0two", 7));
    MakeFile(second, std::string(3000, 's'));
    const char *const texts[] = {"<sacas>\r\n<x/>\r\n</sacas>", "  <LotCreator>a</LotCreator>\t ", "</StoryCreator>", "<PetCreator></PetCreator> "};
    const Texts none{}, one{first}, two{first, second}, broken{first, missing};
    for (uint32_t kind = 0; kind < 6; ++kind) {
        for (const char *text : texts) {
            for (const Texts *files : {&none, &one, &two, &broken}) {
                BothTables(ctx, "upload " + std::to_string(kind), [&](Side &side, Tables tables) {
                    MakeFile(xml, text);
                    Made made(side, world, tables);
                    made.Start();
                    made.LogIn();
                    const cRZString path(xml), description("a <b>description</b>");
                    side.Log("%u", made.web->SubmitUpload(kind, &files->vector, &path, &description));
                    made.DumpAll();
                });
            }
        }
    }
    for (const bool loggedIn : {false, true}) {
        BothTables(ctx, "no upload", [&](Side &side, Tables tables) {
            Made made(side, world, tables);
            made.Start();
            made.LogIn();
            if (!loggedIn) made.service->mSession.mString.clear();
            const cRZString path(missing), description("");
            side.Log("%u", made.web->SubmitUpload(0, &one.vector, &path, &description));
            made.DumpAll();
        });
    }
    for (const std::string &path : {xml, first, second}) RemoveFile(path);
}

// Covers 0x1cc051 0x1cbfb6 0x1cbf83 0x1cc122
DIFF_TEST(WebService_Forms, 0x1cc051)
{
    Services world;
    const Threads threads;
    const std::string file = SandboxFile("web\\part.bin");
    std::string all;
    for (int i = 0; i < 256; ++i) all.push_back(static_cast<char>(i));
    using AddPart = void(__thiscall *)(void *, std::string *, const char *, uint32_t, const char *, const char *, const char *);
    using AddFilePart = void(__thiscall *)(void *, std::string *, const char *, const char *, bool, const char *, const char *);
    for (const char *type : {static_cast<const char *>(nullptr), "text/xml", ""}) {
        for (const char *name : {static_cast<const char *>(nullptr), "a file.txt", ""}) {
            for (const std::string &data : {std::string(), std::string("some data"), all}) {
                Compare(ctx, "a part", [&](Side &side) {
                    Made made(side, world);
                    std::string body = "before";
                    side.Code<AddPart>(0x1cc051)(made.service, &body, data.data(), static_cast<uint32_t>(data.size()), "field", type, name);
                    side.Text("body", body);
                    MakeFile(file, data);
                    for (const bool base64 : {false, true}) {
                        side.Code<AddFilePart>(0x1cbfb6)(made.service, &body, file.c_str(), "field", base64, type, name);
                        side.Text("body", body);
                    }
                    side.Code<void(__thiscall *)(void *, std::string *)>(0x1cbf83)(made.service, &body);
                    side.Text("body", body);
                    cRZHTTPMessage *message = made.Response({0, nullptr, nullptr, nullptr, body});
                    message->mHeaderText = "old";
                    side.Code<void(__thiscall *)(void *, void *)>(0x1cc122)(made.service, message);
                    Dump(side, message);
                    made.ReleaseMessage(message);
                });
            }
        }
    }
    RemoveFile(file);
}

// Covers 0x1cd423
DIFF_TEST(WebService_ReadFile, 0x1cd423)
{
    Services world;
    const Threads threads;
    const std::string file = SandboxFile("web\\read.bin");
    for (const char *text : {static_cast<const char *>(nullptr), "", "contents"}) {
        for (const bool fails : {false, true}) {
            Compare(ctx, "read a file", [&](Side &side) {
                RemoveFile(file);
                if (text != nullptr) MakeFile(file, text);
                std::optional<shape::StandIn> stand;
                if (fails) stand.emplace(0x1c2c6e, shape::OurVirtualBody<cRZFile>(&cRZFile::Read), &StandNoTransfer);
                Made made(side, world);
                char *data = nullptr;
                uint32_t size = 0xabcd;
                const bool read =
                    side.Code<bool(__thiscall *)(void *, char **, uint32_t *, const char *)>(0x1cd423)(made.service, &data, &size, file.c_str());
                side.Log("%d size %u", read, size);
                if (!read) return;
                side.Text("data", std::string(data, size));
                delete[] data;
            });
        }
    }
    RemoveFile(file);
}

// Where the original would go on with memory nobody filled (see Narrowings): ours alone.
DIFF_TEST(WebService_FailedReads, 0x1cd7bd)
{
    Services world;
    const Threads threads;
    const std::string file = SandboxFile("web\\unread.bin");
    MakeFile(file, "</sacas>");
    const Texts none{};
    const cTSWebService::Request request(1, cRZString(SandboxFile("web\\never.txt")));
    Side side{ctx, true, {}};
    gSide = &side;
    {
        Made made(side, world);
        made.Start();
        made.LogIn();
        const shape::StandIn fails(0x1c2c6e, shape::OurVirtualBody<cRZFile>(&cRZFile::Read), &StandNoTransfer);
        cRZHTTPMessage *response = made.Response({0, "0", "OK", nullptr, "a body"});
        if (made.service->SaveBody(response, &request)) ctx.Fail("a body nobody could read was saved");
        if (FileThere(request.mPath.mString)) ctx.Fail("a body nobody could read left a file");
        made.ReleaseMessage(response);
        std::string body = "before";
        made.service->AddFilePart(&body, file.c_str(), "field", false, nullptr, nullptr);
        if (body != "before") ctx.Fail("a part without its file: %s", body.c_str());
        const cRZString path(file), description("");
        if (made.web->SubmitUpload(0, &none.vector, &path, &description) != 0) ctx.Fail("an upload without its data was sent");
        if (made.web->GetErrorCode() != cITSWebService::kErrorBadFile) ctx.Fail("no error for an upload without its data: %u", made.web->GetErrorCode());
        if (made.Requests() != 0) ctx.Fail("%u requests", static_cast<uint32_t>(made.Requests()));
    }
    gSide = nullptr;
    ++ctx.cases;
    RemoveFile(file);
}

// ---- WriteClientEnvironment ----

class LoggedXml : public cIGZXmlWriter {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++references; }
    uint32_t Release() override { return --references; }
    bool StartDocument() override { return Say("document", ""); }
    bool StartElement(const char *name) override { return Say("start", name); }
    bool EndElement(const char *name) override { return Say("end", name); }
    bool StartProcessingInstruction(const char *target) override { return Say("instruction", target); }
    bool EndProcessingInstruction() override { return Say("instruction end", ""); }
    bool Attribute(const char *name, const char *value) override { return Say(name, value); }
    bool Text(const char *text) override { return Say("text", text); }
    bool CData(const char *text) override { return Say("cdata", text); }
    bool Comment(const char *text) override { return Say("comment", text); }
    static bool Say(const char *what, const char *text)
    {
        gSide->Text(what, std::string(text));
        return true;
    }
    uint32_t references = 1;
};

// Covers 0x1cdf55
DIFF_TEST(WebService_Environment, 0x1cdf55)
{
    Services world;
    const Threads threads;
    for (const char *versions : {static_cast<const char *>(nullptr), "", "3.4.5"}) {
        for (const bool common : {false, true}) {
            BothTables(ctx, "environment", [&](Side &side, Tables tables) {
                world.hasCommon = common;
                Made made(side, world, tables);
                LoggedXml xml;
                side.Log("%d", made.web->WriteClientEnvironment(cRZAutoRefCount<cIGZXmlWriter>(&xml), versions));
                side.Log("references %u", xml.references);
                world.hasCommon = true;
            });
        }
    }
}

// ---- the small classes ----

// Covers 0x1ce710 0x1c4a13
DIFF_TEST(WebService_Request, 0x1ce710)
{
    const propfx::ImageHeap heap;
    using Request = cTSWebService::Request;
    Compare(ctx, "a request", [&](Side &side) {
        for (const uint32_t flags : {0u, 1u}) {
            void *block = ::operator new(sizeof(Request));
            std::memset(block, 0x33, sizeof(Request));
            const cRZString path("a path that is longer than sixteen");
            auto *request = side.Code<Request *(__thiscall *)(void *, uint32_t, const cRZString *)>(0x1ce710)(block, 0x55, &path);
            side.Log("%d kind %x files %p refs %u", request == block, request->mKind, request->mFiles, request->mPath.mRefCount);
            side.Text("path", request->mPath);
            side.Log("%d", side.Code<void *(__thiscall *)(void *, uint32_t)>(0x1c4a13)(request, flags) == block);
            if (flags == 0) ::operator delete(block);
        }
    });
}

// Covers 0x1cf76d 0x1cf795 0x1cf629 0x1cf6a3 0x1cf43f
DIFF_TEST(WebService_FileList, 0x1cf76d)
{
    const svcfx::AllocatorScope allocator;
    const propfx::ImageHeap heap;
    const NoExitHandlers exits;
    enum Case { kRelease, kWithEntries, kTwoReferences, kNoReference, kNullEntry, kNullName, kCases };
    for (int i = 0; i < kCases; ++i) {
        BothTables(ctx, "file list, case " + std::to_string(i), [&](Side &side, Tables kind) {
            hookedtable::HookedTable hooked(List::kVTable, 6);
            // The original makes its lists inside CheckIfFilesExist (0x1cecda), inline; here ours gets that side's table.
            List *list = new List;
            if (!side.ours) Made::Table(list) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<void>(List::kVTable)));
            else if (kind == Tables::Hooked) Made::Table(list) = hooked.Word();
            cITSWebService::cICheckIfFilesExistOnServerList *face = list;
            std::vector<cRZString *> names;
            std::vector<List::Entry *> entries;
            for (const char *name : {"first", "second", "third"}) {
                auto *text = new cRZString(name);
                text->AddRef();
                text->AddRef();
                names.push_back(text);
                const bool second = names.size() == 2;
                entries.push_back(i == kNullEntry && second ? nullptr : new List::Entry(i == kNullName && second ? nullptr : text, second));
                list->mEntries.push_back(entries.back());
            }
            for (uint32_t n = 0; n < 5; ++n) {
                if ((i == kNullEntry || i == kNullName) && n == 1) continue; // no name there
                side.Text("name", std::string(face->GetName(n)->ToChar()));
                side.Log("exists %d", face->Exists(n));
            }
            for (const uint32_t iid : {0u, 1u, 0x0d7ea665u, 0x0d7ea664u}) {
                void *out = nullptr;
                const bool answered = face->QueryInterface(iid, &out);
                side.Log("%08x: %d %d refs %u", iid, answered, out == list, list->mRefCount);
                side.Log("no pointer: %d", face->QueryInterface(iid, nullptr));
            }
            list->mRefCount = i == kNoReference ? 0 : i == kTwoReferences ? 2 : 1;
            bool entriesGone = false;
            if (i == kRelease) {
                side.Log("release %u", face->Release());
            } else if (i == kTwoReferences) {
                side.Log("release %u", face->ReleaseWithEntries());
                side.Log("release %u", face->Release());
            } else if (i == kNoReference) {
                side.Log("release %u", face->Release());
                side.Log("release %u", face->ReleaseWithEntries());
                delete list;
            } else {
                side.Log("release %u", face->ReleaseWithEntries());
                entriesGone = true;
            }
            for (cRZString *name : names) {
                side.Log("name: %u references", name->mRefCount);
                delete name;
            }
            if (entriesGone) return;
            for (List::Entry *entry : entries) delete entry;
        });
    }
}

// Covers 0x1cbb18 0x1cbb3d 0x1cbb62
DIFF_TEST(WebService_ServiceGetters, 0x1cbb18)
{
    Services world;
    for (const uint32_t rva : {0x1cbb18u, 0x1cbb3du, 0x1cbb62u}) {
        for (const bool framework : {false, true}) {
            Compare(ctx, "a service", [&](Side &side) {
                world.hasFramework = framework;
                *GameAddress<void *>(0x10c9378) = framework ? &world.framework : nullptr;
                void *held = &world;
                const bool same = side.Code<void **(__thiscall *)(void **)>(rva)(&held) == &held;
                side.Log("%d %s", same, held != nullptr ? static_cast<Fake *>(held)->name : "none");
                if (held != nullptr) Fake::Release(static_cast<Fake *>(held));
                world.Check(side);
                world.hasFramework = true;
                *GameAddress<void *>(0x10c9378) = &world.framework;
            });
        }
    }
}

// ---- the cheat ----

// Covers 0x1d0b7c 0x1d0a61 0x1d0b2d 0x1d0a5b
DIFF_TEST(WebService_PatchCheat, 0x1d0a61)
{
    Services world;
    for (const bool present : {true, false}) {
        Compare(ctx, "registered", [&](Side &side) {
            world.hasCheats = present;
            side.Code<void(__cdecl *)()>(0x1d0b7c)();
            world.Check(side);
            world.hasCheats = true;
        });
    }
    for (const char *line : {"autoPatch -on", "autoPatch -off", "autoPatch -off -on", "autoPatch -off -off", "autoPatch", "autoPatch on", "autoPatch -no"}) {
        BothTables(ctx, line, [&](Side &side, Tables kind) {
            world.settings.clear();
            hookedtable::HookedTable hooked(cCheckForPatchCheat::kVTable, 12);
            auto *cheat = new cCheckForPatchCheat;
            if (!side.ours) Made::Table(cheat) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<void>(cCheckForPatchCheat::kVTable)));
            else if (kind == Tables::Hooked) Made::Table(cheat) = hooked.Word();
            nGZCommandParser::cICommand *command = cheat;
            command->AddRef();
            side.Text("name", std::string(command->GetName()));
            side.Log("description %d, the help %d", cheat->GetDescription()[0] != 0, command->GetHelp(0) == cheat->GetDescription());
            nGZCommandParser::cArguments arguments;
            arguments.Parse(line, 1, 0);
            const cptest::Outcome outcome = cptest::RunGuarded([&] { command->Execute(&arguments); });
            side.Log("threw %d %s, %d switches left", outcome.threw, outcome.detail.c_str(), arguments.UnusedSwitchCount());
            side.Log("released %u", command->Release());
            world.Check(side);
        });
    }
}

} // namespace
