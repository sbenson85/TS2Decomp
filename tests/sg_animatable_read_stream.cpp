// Differential test of nTSSG::cAnimatable's ReadFromStream (primary slot 3, 0x271dc0; lane 261127l,
// src/sg/AnimatableStream.cpp) on the shared fixture tests/sg_animatable_fx.h: the original's body against ours patched
// over it, called at its RVA with `this` the block.
//
// The stream (cIGZIStream fake): GetSint32 (8), GetUint32 (9) and GetFloat32 (12) each write the next tape word to their
// out pointer (logged: a stack local, a block member or a counter cell), GetGZStr (15) sets the next token's text through
// the string's FromChar (slot 4). The tape is written by the format for a drawn kind (now and then wrong) and version
// (7-17, now and then garbage), with drawn flags, floats, the queue's scale and a request count, and cut short now and
// then.
//
// Stood in on both sides, logging every argument: cObject's ReadFromStream 0x25dd70 (ours, verified; answers a drawn
// byte) and nGZSceneGraph::ScaleSkeleton 0xae3cd0 (ours, verified). ReadVec3 0x1a81f0 and ReadRotation 0x1a67f0 run
// as they are (each side its own; both verified), reading the stream.
//
// Fakes beyond the fixture's (argument counts from 0x271dc0's disassembly): the primary's 13 ReadRequest (stream,
// version, out: writes null or a request, counted) and 17 ReadListedRequest (stream, version); the queue's 31 SetScale,
// 36 SetTransforms (two seven-float transforms) and 67 Scale (st0).
//
// Each call notes the answer's low byte, the block's words 0x144-0x157 and 0x17c-0x197, both counters (0x10cca44,
// 0x10cca48) and the fixture's state (every count).
//
// Narrowings (written down for the report): the answer, a bool in al, is compared by its low byte; a word read past the
// tape's end is written 0 (a real stream leaves the word alone, and the original then reads its uninitialised local:
// undetermined). ReadRequest's answer is null or an object with a vbptr at +4, as the original's release assumes.
#include "sg_animatable_fx.h"

#include "sg/SGUtilities.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cObjectStream.h"

#include <cstring>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace {

using animfx::gw;
using drawfx::Fake;
using drawfx::Ret;
using A = nTSSG::animatable_faces::cAnimatableAdapters;

constexpr unsigned kSeeds = 160;
constexpr uint32_t kBodyRva = 0x271dc0;
constexpr uint32_t kKind = 0x7d4f2bb8;
constexpr uint32_t kTrackCounter = 0x10cca44, kReachCounter = 0x10cca48;
const uint32_t kFlags[] = {0, 0, 1, 0x100, 0xffffffffu, 0x80000000u};

uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}
const float kNaN = std::numeric_limits<float>::quiet_NaN(), kInf = std::numeric_limits<float>::infinity();
float AnyFloat(std::mt19937 &rng)
{
    static const float kFloats[] = {0.0f, -0.0f, 1.0f, 1.0f, 0.5f, 2.0f, -1.0f, 100.0f, 1e-30f, kNaN, kInf, -kInf};
    return rng() % 6 ? kFloats[rng() % std::size(kFloats)] : float(int32_t(rng() % 2001) - 1000) / 64.0f;
}

// ---- the tables ----
// cAnimatable's primary (sg/cIAnimatable.h cAnimatableOwnVirtuals): 13 ReadRequest, 17 ReadListedRequest.
inline constexpr auto kPrimarySlots = [] {
    auto r = animfx::NoneSlots<44>();
    r[13] = {3, Ret::Int, true, "ReadRequest", "aua"};
    r[17] = {2, Ret::Int, true, "ReadListedRequest", "au"};
    return r;
}();
inline constexpr drawfx::Iface kPrimary{"cAnimatable", 44, kPrimarySlots.data(), false, drawfx::kTestTable};
// cIChoreoQueue (sg/cIChoreoQueue.h): 31 SetScale, 36 SetTransforms (local, world), 67 Scale.
inline constexpr auto kQueueSlots = [] {
    auto r = animfx::NoneSlots<84>();
    r[31] = {1, Ret::Int, true, "SetScale", "f"};
    r[36] = {2, Ret::Int, true, "SetTransforms", "F7F7"};
    r[67] = {0, Ret::Float, true, "Scale", ""};
    return r;
}();
inline constexpr drawfx::Iface kQueue{"cIChoreoQueue", 84, kQueueSlots.data(), false, drawfx::kTestTable};
// cIGZIStream (build/generated/ifaces/cIGZIStream.h): 8 GetSint32, 9 GetUint32, 12 GetFloat32, 15 GetGZStr.
inline constexpr auto kStreamSlots = [] {
    auto r = animfx::NoneSlots<16>();
    r[8] = {1, Ret::Int, true, "GetSint32", "a"};
    r[9] = {1, Ret::Int, true, "GetUint32", "a"};
    r[12] = {1, Ret::Int, true, "GetFloat32", "a"};
    r[15] = {1, Ret::Int, true, "GetGZStr", "a"};
    return r;
}();
inline constexpr drawfx::Iface kStream{"cIGZIStream", 16, kStreamSlots.data(), false, drawfx::kTestTable};

Fake gStream;

// ---- the tape ----
struct Token {
    uint32_t word;
    std::string text;
};
std::vector<Token> gTape;
size_t gPosition;
uint8_t gObjectAnswer, gScaleAnswer;

void Put(uint32_t word) { gTape.push_back({word, std::string()}); }
void PutFloat(std::mt19937 &rng) { Put(Bits(AnyFloat(rng))); }
void PutTransform(std::mt19937 &rng)
{
    for (unsigned i = 0; i < 7; ++i) PutFloat(rng);
}
uint32_t PutFlag(std::mt19937 &rng)
{
    const uint32_t flag = kFlags[rng() % std::size(kFlags)];
    Put(flag);
    return flag;
}
uint32_t AnyWord(std::mt19937 &rng)
{
    static const uint32_t kWords[] = {0, 1, 7, 0x7fffffffu, 0x80000000u, 0xffffffffu};
    return rng() % 3 ? kWords[rng() % std::size(kWords)] : uint32_t(rng());
}

// The format as 0x271dc0 reads it (sg/AnimatableStream.cpp), for `version`; the tape carries on past a wrong kind or
// version (the reads stop there).
void WriteTape(std::mt19937 &rng, uint32_t version)
{
    gTape.clear();
    gPosition = 0;
    Put(rng() % 8 ? kKind : (rng() % 2 ? kKind + 1 : uint32_t(rng())));
    Put(version);
    gTape.push_back({0, rng() % 2 ? "cAnimatable" : ""});
    PutFloat(rng); // the unused float
    if (PutFlag(rng)) {
        PutTransform(rng);
        PutTransform(rng);
    }
    if (version < 15) {
        PutFlag(rng);
        PutFlag(rng);
        Put(AnyWord(rng));
        Put(AnyWord(rng));
    }
    Put(AnyWord(rng));
    if (version >= 12) Put(AnyWord(rng));
    if (version < 10) Put(AnyWord(rng));
    if (version >= 9) Put(AnyWord(rng));
    if (version >= 11) Put(AnyWord(rng));
    if (version >= 13) PutFloat(rng);
    if (version >= 14) Put(AnyWord(rng));
    if (version >= 16) Put(AnyWord(rng));
    PutTransform(rng);
    Put(rng() % 5);
    if (rng() % 8 == 0 && !gTape.empty()) gTape.resize(rng() % gTape.size());
}

const Token *Take()
{
    if (gPosition >= gTape.size()) {
        ++gPosition;
        return nullptr;
    }
    return &gTape[gPosition++];
}
uint32_t GetWord(Fake &, const uint32_t *a)
{
    const Token *t = Take();
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = t ? t->word : 0u; // the narrowing: past the end, 0
    return t != nullptr;
}
// The string's FromChar (slot 4 of the cRZString table it points at).
uint32_t GetText(Fake &, const uint32_t *a)
{
    const Token *t = Take();
    if (t) {
        using FromChar = void(__thiscall *)(void *, const char *);
        void *const s = reinterpret_cast<void *>(uintptr_t(a[0]));
        (*reinterpret_cast<FromChar *const *>(s))[4](s, t->text.c_str());
    }
    return t != nullptr;
}

// ---- the primary's requests ----
unsigned gWritten[2]; // per ReadRequest call: 0 null, else 1 + the request's index
unsigned gReadCalls;
uint32_t ReadRequest(Fake &, const uint32_t *a)
{
    const unsigned pick = gWritten[gReadCalls++ % 2];
    void *request = nullptr;
    if (pick) {
        request = &gw.objs.requests[pick - 1];
        ++gw.requestBase[pick - 1].refs;
    }
    *reinterpret_cast<void **>(uintptr_t(a[2])) = request;
    return 0;
}

// ---- the stand-ins (both sides) ----
uint8_t __fastcall StandObjectRead(nTSSG::cObjectMembers *self, void *, ifaces::cIGZIStream *stream)
{
    drawfx::Note("cObject ReadFromStream", {drawfx::Ptr(self), drawfx::Ptr(stream), uint32_t(gPosition)});
    return gObjectAnswer;
}
bool StandScale(void *skeleton, float scale, uint32_t skipModel)
{
    drawfx::Note("ScaleSkeleton", {drawfx::Ptr(skeleton), Bits(scale), skipModel});
    return gScaleAnswer & 1;
}

void Build(uint32_t seed, drawfx::Cells &cells)
{
    static constexpr animfx::Thunk kNoThunk[] = {{0, 0}};
    animfx::BuildWorld(seed, cells, kNoThunk, 1, animfx::kAnimFace);
    gw.primary.Reset<kPrimary>(300);
    gw.primary.Embed(gw.block);
    gw.primary.On(13, &ReadRequest);
    gw.foundQueue.Reset<kQueue>(360);
    gw.foundQueue.Embed(&gw.objs.found);
    gStream.Reset<kStream>(720);
    gStream.On(8, &GetWord);
    gStream.On(9, &GetWord);
    gStream.On(12, &GetWord);
    gStream.On(15, &GetText);
    std::mt19937 rng(seed * 69069u + 3u);
    cells.Set(kTrackCounter, uint32_t(rng()));
    cells.Set(kReachCounter, uint32_t(rng()));
}

void NoteWords(const char *what, uint32_t from, uint32_t to)
{
    for (uint32_t at = from; at < to; at += 4) {
        uint32_t w;
        std::memcpy(&w, gw.block + at, 4);
        drawfx::Note(what, {at, w});
    }
}

} // namespace

DIFF_TEST(SG_AnimatableReadStream_ReadFromStream, 0x271dc0)
{
    using Fn = uint32_t(__thiscall *)(void *, void *);
    using ObjectRead = uint8_t(__fastcall *)(nTSSG::cObjectMembers *, void *, ifaces::cIGZIStream *);
    shape::StandIn objectRead{0x25dd70u, static_cast<ObjectRead>(&nTSSG::cObjectStreamAdapters::ReadFromStream), &StandObjectRead};
    shape::StandIn scale{0xae3cd0u, &nGZSceneGraph::ScaleSkeleton, &StandScale};
    sgfx::CheckSides(ctx, "ReadFromStream", kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 2;
        for (unsigned k = 0; k < calls; ++k) {
            const uint32_t version = rng() % 10 ? 7 + rng() % 11 : uint32_t(rng());
            WriteTape(rng, version);
            gObjectAnswer = rng() % 6 ? uint8_t(1 + rng() % 255) : 0;
            gScaleAnswer = uint8_t(rng());
            gw.findMode = rng() % 4 ? 0 : 1 + rng() % 2;
            gw.foundQueue.ReturnsFloat(67, AnyFloat(rng));
            gWritten[0] = rng() % 3 ? 1 + rng() % animfx::kMaxRequests : 0;
            gWritten[1] = rng() % 3 ? 1 + rng() % animfx::kMaxRequests : 0;
            gReadCalls = 0;
            std::optional<shape::CodePatch> patch;
            if (!original) patch.emplace(kBodyRva, reinterpret_cast<const void *>(&A::ReadFromStream));
            const uint32_t answer = ctx.Original<Fn>(kBodyRva)(gw.block, &gStream);
            patch.reset();
            drawfx::Note("answer", {answer & 0xff, uint32_t(gPosition)});
            NoteWords("members", 0x144, 0x158);
            NoteWords("placed", 0x17c, 0x198);
            drawfx::Note("counters", {*GameAddress<uint32_t>(kTrackCounter), *GameAddress<uint32_t>(kReachCounter)});
            animfx::NoteState();
        }
    });
}
