// Differential tests of nTSSG::cAnimRequest (lane 261124q, row SDB-2; src/sg/cAnimRequest.h).
//
// Each side's request comes from its own factory: the game's 0x2b6380 (new 0x100, the constructor 0x2b5e40) and ours
// Create; each is driven through its own tables (the game side through the vtordisp thunks of 0xdb3dc4 and the
// cIGZUnknown table 0xdb3db4).
//
//   SG_AnimRequest_Slots   random calls through both of the request's tables: every cIAnimRequest slot (the 28 setters
//                          over drawn values, texts, choreography requests, callbacks and transforms; the 31 getters;
//                          Read from a drawn script of any version 0 .. 11 or past it, the callback flag set or not;
//                          Write) and the cIGZUnknown's (QueryInterface over the iids, with and without an out, through
//                          both tables; AddRef / Release pairs). Every 8 calls and at the end the request is dumped
//                          through all its getters, with the fakes' counts. The test's references then dropped (the
//                          destructor 0x2b6050 releases the choreography request, the animation and the callback).
//
// Fakes (each read from the code that implements or calls it in the image):
//   streams   cIGZIStream (id 410) and cIGZOStream (id 420), the slots the request calls: GetSint16 6, GetSint32 8,
//             GetUint32 9, GetFloat32 12 and GetGZStr 15, each writing the next word of the side's script (the 16-bit
//             getter its low half; GetGZStr the next text through the string's FromChar(text, length), slot 3, as
//             cRZIStream's 0x1a2d70 fills a cIGZString) and answering true; the output's SetSint16 6, SetSint32 8,
//             SetUint32 9, SetFloat32 12 and SetGZStr 15 logged (the text through the string's ToChar, slot 5) and true.
//             The transform's floats come through the image's quaternion helpers 0x1a67f0 / 0x1a6820 (four
//             Get/SetFloat32) after our ReadVec3 / WriteVec3.
//   director  the COM director static 0x10c9390 (its guard 0x10c93f4 set as constructed), its slot 12 the framework
//             fake (id 460): GetClassObject (3) answers the next of the four callback fakes, counted (a new object's
//             count), and true, as cGZCOMDirector's class factory hands out a cAnimEventCB (0x2b6f00 news 0x10 bytes).
//   callbacks cIAnimEventCB fakes (ids 700-703, plain cIGZUnknown): Read (7) reads u32, u32, s32 id, u32 flags from
//             the stream, as cAnimEventCB's 0x2b6f70; Write (6) writes u32 0x6c9eaf29, u32 1, s32 id, u32 flags, as
//             0x2b7030; both answer true.
//   choreos   cIChoreoRequest faces (ids 300-302, src: sg/cIChoreoRequest.h, 64 slots; the fake's table has 66), their vbptr
//             at +4 to a counted cIGZUnknown fake (ids 310-312), as MSVC lays out cChoreoRequest's face (lane 261121j);
//             Animation (34) answers the choreography's animation (one of the two below, or null), uncounted, as the
//             folded body (shared_vf_266bb1) returns its +0x1c.
//   anims     cIAnimResource faces (ids 320, 321), their vbptr at +4 to a counted cIGZUnknown fake (ids 330, 331),
//             cIAnimResource's virtual cISGResource; InstanceAndResource (32) fills out[0..1] with the anim's two key
//             words and answers out, as cAnimResource's 0xa0f25e.
//
// Narrowings (stricter than the game): the input stream's getters always write (0x2b64d0 stores its locals whether or
// not the read succeeded, so a failing getter would store an uninitialised local); the framework always answers a
// callback for a set flag (0x2b64d0 calls the callback's Read with no null check); texts handed to the setters are never
// null (cRZString::FromChar's strlen).
//
// RVAs these tests reach (status entries cite them): the factory 0x2b6380, the constructor 0x2b5e40, the destructor
// 0x2b6050 and its deleting destructor 0x2b6260, QueryInterface 0x2b680f, Write 0x2b68d0, the slot 11 body 0x2b6bc0,
// and the face thunks 0x2b6283 0x2b62ae 0x2b6364 0x2b6406 0x2b6447 0x2b6457 0x2b647f 0x2b6497 0x2b64a4 0x2b64b7 0x2b64c7
// 0x2b6769 0x2b6784 0x2b67b7 0x2b67c9 0x2b67ef 0x2b68c2 0x2b6a6d 0x2b6ab1 0x2b6bb1 0x2b6bef 0x2b6c31 0x2b6c4d 0x2b6c6d
// 0x2b6c8a 0x2b6ccd 0x2b6d0a 0x2b6d31 0x2b6d4f 0x2b6d78 0x2b6daa 0x2b6e0a 0x2b6e3e 0x2b6e5d 0x2b6e7d 0x2b6e9d 0x2b6ec4
// 0x2b6ed4. The class-id getter 0x2b6400 is called directly (SG_AnimRequest_ClassId).
#include "difftest.h"
#include "sgfx.h"

#include "sg/cAnimRequest.h"

#include <array>
#include <bit>
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSSG::AnimRequestTransform;
using nTSSG::cAnimRequest;
using nTSSG::cIAnimEventCB;
using nTSSG::cIAnimRequest;
using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;

constexpr uint32_t kFactory = 0x2b6380;
constexpr uint32_t kClassIdGetter = 0x2b6400;
constexpr uint32_t kObjectTag = 0x7b000000;
constexpr int kUnknownOffset = 0xf0; // the cIGZUnknown in the game's object (0x100 bytes)
constexpr uint32_t kDirectorCell = 0x10c9390, kDirectorGuard = 0x10c93f4;
using FactoryFn = cIGZUnknown *(__cdecl *)();
using ClassIdFn = uint32_t(__cdecl *)();

difftest::Context *gCtx;

// ---- the streams ----
inline constexpr Slot kIStreamSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {1, Ret::Int, false, "Skip", "u"},
    {1, Ret::Int, false, "GetSint8", "a"},       {1, Ret::Int, false, "GetUint8", "a"},
    {1, Ret::Int, true, "GetSint16", "a"},       {1, Ret::Int, false, "GetUint16", "a"},
    {1, Ret::Int, true, "GetSint32", "a"},       {1, Ret::Int, true, "GetUint32", "a"},
    {1, Ret::Int, false, "GetSint64", "a"},      {0, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "GetFloat32", "a"},      {1, Ret::Int, false, "GetFloat64", "a"},
    {2, Ret::Int, false, "GetRZCharStr", "au"},  {1, Ret::Int, true, "GetGZStr", "a"},
};
inline constexpr drawfx::Iface kIStream{"cIGZIStream", 16, kIStreamSlots, false, drawfx::kTestTable};

inline constexpr Slot kOStreamSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {1, Ret::Int, false, "SetUint8", "b"},
    {1, Ret::Int, true, "SetSint16", "u"},       {1, Ret::Int, false, "SetUint16", "u"},
    {1, Ret::Int, true, "SetSint32", "u"},       {1, Ret::Int, true, "SetUint32", "u"},
    {0, Ret::Int, false, "", ""},                {0, Ret::Int, false, "", ""},
    {1, Ret::Int, true, "SetFloat32", "f"},      {0, Ret::Int, false, "", ""},
    {1, Ret::Int, false, "SetRZCharStr", "s"},   {1, Ret::Int, true, "SetGZStr", "a"},
};
inline constexpr drawfx::Iface kOStream{"cIGZOStream", 16, kOStreamSlots, false, drawfx::kTestTable};

// ---- the director's framework (cIGZCOM: GetClassObject 3) ----
inline constexpr Slot kFrameworkSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {3, Ret::Int, true, "GetClassObject", "uua"},
};
inline constexpr drawfx::Iface kFramework{"cIGZCOM", 4, kFrameworkSlots, false, drawfx::kTestTable};

// ---- the event callback (src/sg/cIAnimRequest.h) ----
inline constexpr Slot kCallbackSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {1, Ret::Int, false, "SetEventId", "u"},
    {1, Ret::Int, false, "SetFlags", "u"},       {0, Ret::Int, false, "Fire", ""},
    {1, Ret::Int, true, "Write", "a"},           {1, Ret::Int, true, "Read", "a"},
};
inline constexpr drawfx::Iface kCallback{"cIAnimEventCB", 8, kCallbackSlots, false, drawfx::kTestTable};

// ---- the choreography request's face (66 slots: Animation 34) and the animation's (InstanceAndResource 32) ----
template <size_t N> constexpr std::array<Slot, N> FaceTable(unsigned settled, Slot slot)
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[settled] = slot;
    return t;
}
inline constexpr auto kChoreoSlots = FaceTable<66>(34, {0, Ret::Int, true, "Animation", ""});
inline constexpr drawfx::Iface kChoreo{"cIChoreoRequest", 66, kChoreoSlots.data(), false, drawfx::kTestTable};
inline constexpr auto kAnimSlots = FaceTable<33>(32, {1, Ret::Int, true, "InstanceAndResource", "a"});
inline constexpr drawfx::Iface kAnim{"cIAnimResource", 33, kAnimSlots.data(), false, drawfx::kTestTable};

constexpr unsigned kCallbacks = 4, kChoreos = 3, kAnims = 2;

struct Counted {
    sgfx::TagFace face; // vtable (faceFake's thunks), vbptr to `base`
    Fake faceFake;
    Fake base; // the virtual cIGZUnknown, counted
};

struct World {
    Fake in, out, framework;
    Fake callback[kCallbacks];
    Counted choreo[kChoreos]; // faceFake.value[0]: which animation Animation answers (kAnims: none)
    Counted anim[kAnims];     // faceFake.value[0..1]: the key words
    std::vector<uint32_t> words; // the input script
    std::vector<std::string> texts;
    size_t wordAt = 0, textAt = 0;
    unsigned handed = 0; // callbacks the framework handed out
    void *directorVt[16];
};
World w;

// ---- handlers ----
uint32_t NextWord() { return w.wordAt < w.words.size() ? w.words[w.wordAt++] : 0; }

uint32_t InWord(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = NextWord();
    return 1;
}
uint32_t InHalf(Fake &, const uint32_t *a)
{
    *reinterpret_cast<uint16_t *>(uintptr_t(a[0])) = uint16_t(NextWord());
    return 1;
}
uint32_t InText(Fake &, const uint32_t *a)
{
    const char *const text = w.textAt < w.texts.size() ? w.texts[w.textAt++].c_str() : "";
    void *const s = reinterpret_cast<void *>(uintptr_t(a[0]));
    using FromCharFn = void(__thiscall *)(void *, const char *, uint32_t);
    reinterpret_cast<FromCharFn>((*static_cast<void ***>(s))[3])(s, text, uint32_t(std::strlen(text)));
    return 1;
}
uint32_t OutTrue(Fake &, const uint32_t *) { return 1; }
uint32_t OutText(Fake &, const uint32_t *a)
{
    void *const s = reinterpret_cast<void *>(uintptr_t(a[0]));
    using ToCharFn = const char *(__thiscall *)(void *);
    sgfx::NoteText("written text", reinterpret_cast<ToCharFn>((*static_cast<void ***>(s))[5])(s));
    return 1;
}

uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    Fake &cb = w.callback[w.handed++ % kCallbacks];
    ++cb.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &cb;
    return 1;
}
void *__fastcall DirectorFramework(void *, void *) { return &w.framework; }

// cAnimEventCB's Read 0x2b6f70 / Write 0x2b7030.
uint32_t CallbackRead(Fake &self, const uint32_t *a)
{
    auto *const s = reinterpret_cast<ifaces::cIGZIStream *>(uintptr_t(a[0]));
    uint32_t classId = 0, version = 0, flags = 0;
    int32_t id = 0;
    s->GetUint32(&classId);
    s->GetUint32(&version);
    s->GetSint32(&id);
    s->GetUint32(&flags);
    self.value[0] = uint32_t(id);
    self.value[1] = flags;
    return 1;
}
uint32_t CallbackWrite(Fake &self, const uint32_t *a)
{
    auto *const s = reinterpret_cast<ifaces::cIGZOStream *>(uintptr_t(a[0]));
    s->SetUint32(cIAnimEventCB::kClassId);
    s->SetUint32(1);
    s->SetSint32(int32_t(self.value[0]));
    s->SetUint32(self.value[1]);
    return 1;
}

uint32_t ChoreoAnimation(Fake &self, const uint32_t *)
{
    const uint32_t k = self.value[0];
    return k < kAnims ? P(&w.anim[k].face) : 0;
}
uint32_t AnimKey(Fake &self, const uint32_t *a)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = self.value[0];
    out[1] = self.value[1];
    return a[0];
}

void MakeCounted(Counted &c, uint32_t faceId, uint32_t baseId, bool choreo)
{
    c.base.Reset<sgfx::kUnknown>(baseId);
    if (choreo) c.faceFake.Reset<kChoreo>(faceId);
    else c.faceFake.Reset<kAnim>(faceId);
    c.face.vbptr = c.face.vbtable;
    c.face.vbtable[0] = -4;
    c.face.vbtable[1] = int32_t(P(&c.base) - P(&c.face.vbptr));
    c.faceFake.Embed(&c.face);
    drawfx::AddRange(&c.face, sizeof(c.face), 0x7d000000 | (faceId << 8));
}

const char *const kTexts[] = {"", "a", "walk", "a-somewhat-longer-animation-name-for-the-heap", "x2", "Idle_Sit"};

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    w.in.Reset<kIStream>(410);
    w.in.On(6, &InHalf);
    w.in.On(8, &InWord);
    w.in.On(9, &InWord);
    w.in.On(12, &InWord);
    w.in.On(15, &InText);
    w.out.Reset<kOStream>(420);
    for (unsigned s : {6u, 8u, 9u, 12u}) w.out.On(s, &OutTrue);
    w.out.On(15, &OutText);
    w.framework.Reset<kFramework>(460);
    w.framework.On(3, &GetClassObject);
    for (unsigned i = 0; i < kCallbacks; ++i) {
        w.callback[i].Reset<kCallback>(700 + i);
        w.callback[i].On(6, &CallbackWrite);
        w.callback[i].On(7, &CallbackRead);
        w.callback[i].value[0] = 0x100 + i;
        w.callback[i].value[1] = seed + i;
    }
    for (unsigned i = 0; i < kChoreos; ++i) {
        MakeCounted(w.choreo[i], 300 + i, 310 + i, true);
        w.choreo[i].faceFake.On(34, &ChoreoAnimation);
        w.choreo[i].faceFake.value[0] = (seed + i) % (kAnims + 1);
    }
    for (unsigned i = 0; i < kAnims; ++i) {
        MakeCounted(w.anim[i], 320 + i, 330 + i, false);
        w.anim[i].faceFake.On(32, &AnimKey);
        w.anim[i].faceFake.value[0] = 0x4000 + seed * 3 + i;
        w.anim[i].faceFake.value[1] = 0x9000 + seed * 5 + i;
    }
    w.words.clear();
    w.texts.clear();
    w.wordAt = w.textAt = 0;
    w.handed = 0;
    std::memset(w.directorVt, 0, sizeof w.directorVt);
    w.directorVt[12] = reinterpret_cast<void *>(&DirectorFramework);
    cells.Set(kDirectorCell, w.directorVt);
    cells.Set(kDirectorGuard, uint32_t(INT32_MIN));
}

void NoteWorld()
{
    for (const Fake &c : w.callback) drawfx::Note("callback at end", {c.id, uint32_t(c.refs), c.value[0], c.value[1]});
    for (const Counted &c : w.choreo) drawfx::Note("choreo at end", {c.base.id, uint32_t(c.base.refs)});
    for (const Counted &c : w.anim) drawfx::Note("anim at end", {c.base.id, uint32_t(c.base.refs)});
    drawfx::Note("handed", w.handed);
}

// ---- drawn values ----
uint32_t DrawWord(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 1;
    case 2: return rng() % 16;
    case 3: return 0xffffffffu - rng() % 4;
    default: return rng();
    }
}
float DrawFloat(std::mt19937 &rng)
{
    static constexpr float kSpecial[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 1e30f, -1e-30f, 3.25f};
    return rng() % 3 ? float(int(rng() % 2001) - 1000) * 0.125f : kSpecial[rng() % std::size(kSpecial)];
}
uint32_t DrawFlags(std::mt19937 &rng)
{
    return (uint32_t(rng() % 8) << 29) | (rng() % 2 ? rng() & 0x1fffffffu : 0);
}
const char *DrawText(std::mt19937 &rng) { return kTexts[rng() % std::size(kTexts)]; }

// A script for Read: the words every version may read (more than the longest, so the version decides how many), texts
// for the four GZStr reads, word 1 the version (0 .. 11, or one past any) and the callback flags 0 or 1 often.
void DrawScript(std::mt19937 &rng)
{
    w.words.clear();
    w.texts.clear();
    w.wordAt = w.textAt = 0;
    static constexpr uint32_t kVersions[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 11, 11, 12, 0x80000000u};
    w.words.push_back(rng() % 2 ? cAnimRequest::kClassId : rng());
    w.words.push_back(kVersions[rng() % std::size(kVersions)]);
    for (unsigned i = 0; i < 48; ++i) {
        const unsigned k = rng() % 4;
        w.words.push_back(k == 0 ? std::bit_cast<uint32_t>(DrawFloat(rng)) : k == 1 ? DrawFlags(rng) : DrawWord(rng));
    }
    for (unsigned i = 0; i < 4; ++i) w.texts.push_back(DrawText(rng));
    drawfx::Note("script version", w.words[1]);
}

// ---- the request ----
struct Request {
    cIGZUnknown *unknown = nullptr;
    cIAnimRequest *face = nullptr;
};

Request Make(bool original)
{
    Request r;
    r.unknown = original ? gCtx->Original<FactoryFn>(kFactory)() : cAnimRequest::Create();
    drawfx::AddRange(reinterpret_cast<uint8_t *>(r.unknown) - kUnknownOffset, cAnimRequest::kSize, kObjectTag);
    drawfx::Note("first count", r.unknown->AddRef());
    void *face = nullptr;
    drawfx::Note("query face", {uint8_t(r.unknown->QueryInterface(cIAnimRequest::kIid, &face)), drawfx::Norm(P(face))});
    r.face = static_cast<cIAnimRequest *>(face);
    return r;
}

void Drop(const Request &r)
{
    drawfx::Note("face release", r.face->Release());
    drawfx::Note("last release", r.unknown->Release());
}

void NoteFloat(const char *label, float f) { drawfx::Note(label, std::bit_cast<uint32_t>(f)); }

void NoteKey(cIAnimRequest *q)
{
    uint32_t key[4] = {0xa1a1a1a1u, 0xb2b2b2b2u, 0xc3c3c3c3u, 0xd4d4d4d4u};
    uint32_t *const r = q->GetAnimationKey(key + 1);
    drawfx::Note("animation key", {uint32_t(r - key), key[0], key[1], key[2], key[3]});
}

void Dump(cIAnimRequest *q)
{
    drawfx::Note("flags", {q->GetFlags(), uint8_t(q->IsFlagKind())});
    sgfx::NoteText("anim name", q->GetAnimName());
    sgfx::NoteText("tag", q->GetTag());
    drawfx::Note("ints", {uint32_t(q->GetRequestKind()), uint32_t(q->GetAnimType()), uint32_t(q->GetBehaviorGuid()),
                          uint32_t(q->GetSyncTick()), uint32_t(q->GetTargetId()), uint32_t(q->GetTargetSlot()),
                          uint32_t(q->GetStatus()), uint32_t(q->GetObjectId()), uint32_t(q->GetContainerId())});
    drawfx::Note("shorts", {uint32_t(uint16_t(q->GetStackObjectId())), uint32_t(uint16_t(q->GetEventTree()))});
    drawfx::Note("bools", {uint8_t(q->GetInterruptible()), uint8_t(q->GetBlendIn()), uint8_t(q->GetBlendOut()),
                           uint8_t(q->GetSameFamilyOnly())});
    NoteFloat("float 68", q->GetSpeedFactor());
    NoteFloat("float 6c", q->GetUnidentified6C());
    NoteFloat("float 70", q->GetSyncTime());
    const AnimRequestTransform *const t = q->GetTransform();
    drawfx::Note("transform at", drawfx::Norm(P(t)));
    uint32_t tw[7];
    std::memcpy(tw, t, sizeof tw);
    drawfx::Note("transform", {tw[0], tw[1], tw[2], tw[3], tw[4], tw[5], tw[6]});
    sgfx::NoteText("text b0", q->GetAnimSpec());
    uint32_t second = 0x5e5e5e5eu;
    const int32_t first = q->GetAnchor(&second);
    drawfx::Note("pair", {uint32_t(first), second});
    int32_t a = 0x11, b = 0x22, c = 0x33;
    q->GetTreeFrame(&a, &b, &c);
    drawfx::Note("triple", {uint32_t(a), uint32_t(b), uint32_t(c)});
    drawfx::Note("held", {drawfx::Norm(P(q->GetChoreoRequest())), drawfx::Norm(P(q->GetAnimation())),
                          drawfx::Norm(P(q->GetEventCallback()))});
    NoteKey(q);
    for (const Fake &cb : w.callback) drawfx::Note("callback", {cb.id, uint32_t(cb.refs), cb.value[0], cb.value[1]});
    for (const Counted &c : w.choreo) drawfx::Note("choreo", {c.base.id, uint32_t(c.base.refs)});
    for (const Counted &c : w.anim) drawfx::Note("anim", {c.base.id, uint32_t(c.base.refs)});
}

const uint32_t kIids[] = {cIAnimRequest::kIid, 1, 0, cIAnimEventCB::kIid, cAnimRequest::kClassId, 0x9d0ce61};

void Operate(const Request &r, unsigned op, std::mt19937 &rng)
{
    cIAnimRequest *const q = r.face;
    switch (op) {
    case 0: q->SetFlags(DrawFlags(rng)); break;
    case 1: q->SetAnimName(DrawText(rng)); break;
    case 2: q->SetTag(DrawText(rng)); break;
    case 3: q->SetRequestKind(int32_t(DrawWord(rng))); break;
    case 4: q->SetAnimType(int32_t(DrawWord(rng))); break;
    case 5:
    case 6: {
        const unsigned k = rng() % (kChoreos + 1);
        if (k < kChoreos && rng() % 3 == 0) w.choreo[k].faceFake.value[0] = rng() % (kAnims + 1);
        q->SetChoreoRequest(k < kChoreos ? reinterpret_cast<nGZSceneDBAnim::cIChoreoRequest *>(&w.choreo[k].face) : nullptr);
        break;
    }
    case 7: q->SetStackObjectId(int16_t(DrawWord(rng))); break;
    case 8: q->SetBehaviorGuid(int32_t(DrawWord(rng))); break;
    case 9: q->SetEventTree(int16_t(DrawWord(rng))); break;
    case 10: {
        const unsigned k = rng() % (kCallbacks + 1);
        q->SetEventCallback(k < kCallbacks ? reinterpret_cast<cIAnimEventCB *>(&w.callback[k]) : nullptr);
        break;
    }
    case 11: q->SetInterruptible(rng() % 2 != 0); break;
    case 12: q->SetSpeedFactor(DrawFloat(rng)); break;
    case 13: q->SetUnidentified6C(DrawFloat(rng)); break;
    case 14: q->SetSyncTime(DrawFloat(rng)); break;
    case 15: q->SetBlendIn(rng() % 2 != 0); break;
    case 16: q->SetBlendOut(rng() % 2 != 0); break;
    case 17: q->SetSyncTick(int32_t(DrawWord(rng))); break;
    case 18: q->SetTargetId(int32_t(DrawWord(rng))); break;
    case 19: {
        AnimRequestTransform t;
        float *const f = reinterpret_cast<float *>(&t);
        for (unsigned i = 0; i < 7; ++i) f[i] = DrawFloat(rng);
        q->SetTransform(&t);
        break;
    }
    case 20: q->SetTargetSlot(int32_t(DrawWord(rng))); break;
    case 21: q->SetSameFamilyOnly(rng() % 2 != 0); break;
    case 22: q->SetStatus(int32_t(DrawWord(rng))); break;
    case 23: q->SetObjectId(int32_t(DrawWord(rng))); break;
    case 24: q->SetAnimSpec(DrawText(rng)); break;
    case 25: {
        const int32_t first = int32_t(DrawWord(rng));
        q->SetAnchor(first, DrawWord(rng));
        break;
    }
    case 26: q->SetContainerId(int32_t(DrawWord(rng))); break;
    case 27: {
        const int32_t a = int32_t(DrawWord(rng)), b = int32_t(DrawWord(rng));
        q->SetTreeFrame(a, b, int32_t(DrawWord(rng)));
        break;
    }
    case 28:
    case 29:
    case 30:
        DrawScript(rng);
        drawfx::Note("read", uint8_t(q->Read(reinterpret_cast<ifaces::cIGZIStream *>(&w.in))));
        drawfx::Note("read to", {uint32_t(w.wordAt), uint32_t(w.textAt)});
        break;
    case 31:
    case 32: drawfx::Note("write", uint8_t(q->Write(reinterpret_cast<ifaces::cIGZOStream *>(&w.out)))); break;
    case 33: { // QueryInterface through either table
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
        const bool withOut = rng() % 6 != 0;
        const bool r1 = rng() % 2 ? r.unknown->QueryInterface(iid, withOut ? &out : nullptr)
                                  : q->QueryInterface(iid, withOut ? &out : nullptr);
        const bool answered = withOut && P(out) != 0x5a5a5a5au;
        drawfx::Note("query", {iid, uint8_t(r1), uint8_t(answered), answered ? drawfx::Norm(P(out)) : 0});
        if (r1 && answered) {
            if (iid == cIAnimRequest::kIid) static_cast<cIAnimRequest *>(out)->Release();
            else static_cast<cIGZUnknown *>(out)->Release();
        }
        break;
    }
    case 34: {
        const uint32_t up = rng() % 2 ? r.unknown->AddRef() : q->AddRef();
        drawfx::Note("counts", {up, rng() % 2 ? r.unknown->Release() : q->Release()});
        break;
    }
    case 35: NoteKey(q); break;
    case 36: { // the world: an animation's key words
        Counted &a = w.anim[rng() % kAnims];
        a.faceFake.value[rng() % 2] = DrawWord(rng);
        break;
    }
    case 37: { // the getters, one at a time
        switch (rng() % 8) {
        case 0: drawfx::Note("flags", q->GetFlags()); break;
        case 1: drawfx::Note("kind", uint8_t(q->IsFlagKind())); break;
        case 2: drawfx::Note("choreo", drawfx::Norm(P(q->GetChoreoRequest()))); break;
        case 3: drawfx::Note("animation", drawfx::Norm(P(q->GetAnimation()))); break;
        case 4: drawfx::Note("callback", drawfx::Norm(P(q->GetEventCallback()))); break;
        case 5: NoteFloat("f68", q->GetSpeedFactor()); break;
        case 6: sgfx::NoteText("name", q->GetAnimName()); break;
        default: drawfx::Note("short 60", uint32_t(uint16_t(q->GetStackObjectId()))); break;
        }
        break;
    }
    default: Dump(q); break; // 38
    }
}

} // namespace

// Random calls through both tables of each side's request.
DIFF_TEST(SG_AnimRequest_Slots, 0x2b6380)
{
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "slots", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const Request r = Make(original);
        Dump(r.face);
        for (int k = 0; k < 64; ++k) {
            const unsigned op = rng() % 39;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            Operate(r, op, rng);
            if (k % 8 == 7) Dump(r.face);
        }
        Dump(r.face);
        Drop(r);
        NoteWorld();
    });
}

// The class-id getter, called directly.
DIFF_TEST(SG_AnimRequest_ClassId, 0x2b6400)
{
    const uint32_t original = ctx.Original<ClassIdFn>(kClassIdGetter)();
    const uint32_t ours = cAnimRequest::ClassId();
    if (original != ours || ours != 0x9d0ce69) ctx.Fail("class id: original 0x%x, ours 0x%x", original, ours);
}
