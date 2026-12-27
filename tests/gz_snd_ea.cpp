// Differential tests for cGZSndEa and cGZSndEa3d (src/gz/cGZSndEa.h, src/gz/cGZSndEa3d.h), both whole classes in the
// standalone shape.
//
// SndEa_Run: a sound built by the original constructor (0xb13e57, 3D 0xb155a8) or factory (0xb12bcd, 0xb12bb4) against one
// built by ours, each driven through its own vtables, all 7 (3D: 9) faces, by the same random operations, and destroyed by
// its last Release or by the deleting destructor. The mixer (isnd::*) is a set of stand-ins on both sides, which log their
// arguments and keep what the sound hands them: the packets (their samples are logged), the two callbacks, which an
// operation of its own calls as the mixer thread would, and the filter nodes. The sound system, the renderer, the data
// sources, the completion functions and the filters are recording fakes. Compared after every operation: the result, every
// field, the two packet lists with the packets' contents, the shared services, the log and every fake's count.
//
// SndEa_Deviations: what ours does where the original crashes or miscounts (the DEVIATIONs in src/), on ours alone.
//
// Narrowed: (the original's answer is undefined there)
// - a sound source has a frame size of at least a byte (0xb150fa divides by it), a 16-bit stereo one a whole number of
//   frames (0xb14f77 writes past the end otherwise);
// - a source is not taken away with a null one (0xb1481c: 0xb14868 calls it);
// - nothing follows an Init that found no services (0xb142c5: 0xb142e4 counts the user, and the next Play calls a null system);
// - nothing follows a Play whose first packet could not be had (0xb145c4: 0xb1467d leaves the mixer the player);
// - the filters' own reference counts are not compared (0xb16195 and 0xb16740 miscount them), but ours must balance;
// - the submitted packet's channels past the second and its `continues` bit are not logged (0xb1543b: 0xb154f1 keeps the bit the
//   stack had, and the mixer reads neither here);
// - the head-relative argument is a bool with junk above it (0xb15972: 0xb15976 stores the low byte as it is);
// - a filter node's memory is zeroed first (0xb162aa: 0xb162e9 and 0xb162ff release what it held);
// - words the constructors never write (0xb13e57, 3D 0xb155a8) are filled alike before the first operation (kUnwritten).
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "impfx.h"
#include "shape.h"
#include "test_helpers.h" // AtexitRedirect: 0xb14f77 has a static vector
#include "ts_services_fixture.h"

#include "audio/EaSoundMixer.h"
#include "audio/EaSoundMixerTypes.h"
#include "game/game.h"
#include "gz/cGZSndEa3d.h"
#include "gz/cGZWinGrid.h" // wingrid::Pool
#include "rz/RZMemory.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <iterator>
#include <new>
#include <random>
#include <stdexcept>
#include <vector>

namespace snd_ea_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr uint32_t kTag = 0x7d000000, kFilterTag = 0x7c000000, kPacketTag = 0x7b000000;
enum : unsigned { kFramework, kSystem, kRenderer, kEaRenderer, kSourceA, kSourceB, kFunctionA, kFunctionB, kPlain };
constexpr svcfx::ValueKinds kValueKinds[] = {{kSourceA, "ddd"}, {kSourceB, "ddd"}};
Obj gFilter[2]; // not among svcfx's fakes: their counts are not compared

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }

struct Node { // a filter node in the mixer's memory
    alignas(8) uint8_t memory[0x30];
    uint16_t order;
    void(__cdecl *destroy)(isnd::MixNode *);
    int(__cdecl *process)(isnd::MixNode *, int, float *, float *, int);
};

struct World {
    bool system, renderer; // what the framework has
    uint32_t failRate;     // one in so many mixer and source calls fails (0: none)
    bool over;             // the voice has ended
    uint32_t channels;     // the voice's
    uint32_t clock, sinceProgress;
    float view[24]; // the listener's position, top, front, second position, the matrix (9), the factors (3)
    gzsnd::SndDataFormat format[2];

    isnd::PacketReleased released;
    isnd::FramesPlayed played;
    void *context;
    std::vector<const uint8_t *> submitted;
    std::vector<Node *> nodes;
    uint32_t mallocs; // blocks the sounds' packets hold
    uint32_t mallocCalls;
    int players;      // the mixer has
    bool voiceMade;   // by the last PlayPackets
};
World gWorld;

// What the runs have seen, on the original's side.
struct Seen {
    unsigned streamed, whole, stereoSplit, madeSigned, ended, loops, stopAfterFade, nodes, atListener, deletedInFinish,
        largeBlock, smallBlock, noServices, openFailed, fadedOver, elapsedCapped, noPacket, shutDownEnded;
} gSeen;
bool gOriginal; // the side that runs

bool Fails() { return gWorld.failRate && Draw(gWorld.failRate) == 0; }
int Status() { return Fails() ? -1 - int(Draw(3)) : int(Draw(5)); }
void Note(uint32_t rva) { Ev(0xea000000u | rva); }
uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}
uint32_t Hash(const void *data, size_t size)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < size; ++i) h = (h ^ static_cast<const uint8_t *>(data)[i]) * 16777619u;
    return h;
}
void EvText(const char *text)
{
    Ev(uint32_t(std::strlen(text)));
    Ev(Hash(text, std::strlen(text)));
}

// ---- the mixer, stood in for on both sides ----

void DestroyNodes(int order) // -1: all
{
    difftest::NotCounted bookkeeping;
    for (size_t i = 0; i < gWorld.nodes.size();) {
        Node *const node = gWorld.nodes[i];
        if (order >= 0 && node->order != order) {
            ++i;
            continue;
        }
        gWorld.nodes.erase(gWorld.nodes.begin() + ptrdiff_t(i));
        node->destroy(reinterpret_cast<isnd::MixNode *>(node->memory));
        delete node;
    }
}

void __cdecl EaEnter() { Note(0xe7362); }
void __cdecl EaLeave() { Note(0xe7370); }
uint32_t __cdecl EaPlayerSize(int packets) { Note(0xe78fe), Ev(uint32_t(packets)); return 0x120; }
int __cdecl EaCreatePlayer(isnd::PacketReleased released, isnd::FramesPlayed played, void *context, void *memory, uint32_t size)
{
    Note(0xe7912), Ev(svcfx::Norm(P(context))), Ev(memory != nullptr), Ev(size), Ev(Hash(memory, size));
    gWorld.released = released, gWorld.played = played, gWorld.context = context;
    const int player = Fails() ? -1 - int(Draw(3)) : int(Draw(3));
    gWorld.players += player >= 0;
    return player;
}
int __cdecl EaReleasePlayer(int player)
{
    Note(0xe7e03), Ev(uint32_t(player));
    --gWorld.players;
    return Status();
}
int __cdecl EaDefaultSound(isnd::PacketSound *sound)
{
    Note(0xe8411);
    for (size_t i = 0; i < sizeof *sound; ++i) reinterpret_cast<uint8_t *>(sound)[i] = uint8_t(gRng());
    return 0;
}
int __cdecl EaDefaultControls(isnd::PacketControls *controls)
{
    Note(0xe83ce);
    for (size_t i = 0; i < sizeof *controls; ++i) reinterpret_cast<uint8_t *>(controls)[i] = uint8_t(gRng());
    return 0;
}
int __cdecl EaPlayPackets(int player, const isnd::PacketFormat *format, const isnd::PacketSound *sound,
                          isnd::PacketControls *controls)
{
    Note(0xe79ae), Ev(uint32_t(player)), Ev(Hash(format, sizeof *format)), Ev(Hash(sound, sizeof *sound));
    Ev(Hash(controls, sizeof *controls));
    gWorld.over = false;
    gWorld.submitted.clear();
    gWorld.voiceMade = !Fails();
    return gWorld.voiceMade ? 0x100 + int(Draw(16)) : -1 - int(Draw(9));
}
// Slots past the second channel and `continues` are what the original's stack held; the mixer reads neither here.
int __cdecl EaSubmit(int player, const isnd::Packet *packet)
{
    difftest::NotCounted bookkeeping;
    const auto &format = reinterpret_cast<const isnd::PacketFormat &>(packet->unidentified00);
    const uint32_t bytes = uint32_t(packet->frames) * (format.codec == isnd::kCodecSigned8 ? 1 : 2);
    Note(0xe7cef), Ev(uint32_t(player)), Ev(packet->unidentified00), Ev(uint32_t(packet->frames)), Ev(packet->unidentified08);
    Ev(Hash(packet->samples[0], bytes));
    Ev(packet->samples[1] ? uint32_t(packet->samples[1] - packet->samples[0]) : ~0u);
    // Only a 16-bit source's right channel is ever written; another one's is what the memory held.
    const uint16_t bits = *reinterpret_cast<const uint16_t *>(static_cast<const uint8_t *>(gWorld.context) + 0xba);
    if (packet->samples[1] && bits == 16) Ev(Hash(packet->samples[1], bytes));
    if (gOriginal) (format.codec == isnd::kCodecSigned8 ? gSeen.madeSigned : gSeen.stereoSplit) += format.channelCount == 2;
    gWorld.submitted.push_back(packet->samples[0]);
    return Status();
}
int __cdecl EaStop(int player)
{
    Note(0xe8014), Ev(uint32_t(player));
    gWorld.over = true;
    DestroyNodes(-1);
    return Status();
}
int __cdecl EaFade(int id, int ticks, int volume)
{
    Note(0xe806b), Ev(uint32_t(id)), Ev(uint32_t(ticks)), Ev(uint32_t(volume));
    return Status();
}
int __cdecl EaSetVolume(int id, int volume) { Note(0xe8172), Ev(uint32_t(id)), Ev(uint32_t(volume)); return Status(); }
int __cdecl EaGetVolume(int id)
{
    Note(0xe8375), Ev(uint32_t(id));
    return Fails() ? -1 : int(Draw(128));
}
int __cdecl EaAzimuth(int id, int azimuth, int elevation)
{
    Note(0xe823a), Ev(uint32_t(id)), Ev(uint32_t(azimuth)), Ev(uint32_t(elevation));
    if (gOriginal) gSeen.atListener += elevation == INT32_MIN;
    return Status();
}
int __cdecl EaPitch(int id, int pitch) { Note(0xe82d1), Ev(uint32_t(id)), Ev(uint32_t(pitch)); return Status(); }
int __cdecl EaIsOver(int id) { Note(0xe8354), Ev(uint32_t(id)); return gWorld.over ? 0x10000 : 0; }
int __cdecl EaDelay() { Note(0xe83bd); return int(Draw(120)); }
int __cdecl EaDry(int id, int8_t level) { Note(0xe845e), Ev(uint32_t(id)), Ev(uint32_t(int32_t(level))); return Status(); }
int __cdecl EaSend(int id, int bus, int level)
{
    Note(0xe84fc), Ev(uint32_t(id)), Ev(uint32_t(bus)), Ev(uint32_t(level));
    return Status();
}
int __cdecl EaTempo(int id, int tempo) { Note(0xe85af), Ev(uint32_t(id)), Ev(uint32_t(tempo)); return Status(); }
int __cdecl EaLowpass(int id, int cutoff) { Note(0xe862f), Ev(uint32_t(id)), Ev(uint32_t(cutoff)); return Status(); }
int __cdecl EaHighpass(int id, int cutoff) { Note(0xe8684), Ev(uint32_t(id)), Ev(uint32_t(cutoff)); return Status(); }

// The mixer builds a node for each channel of a voice that plays, in zeroed memory it fills the MixNode of afterwards.
int __cdecl EaAddNode(int id, const isnd::VoiceNodeParams *params)
{
    difftest::NotCounted bookkeeping;
    Note(0xe86d9), Ev(uint32_t(id)), Ev(uint32_t(params->size)), Ev(params->order);
    if (id < 0 || Fails()) return -1;
    for (uint32_t channel = 0; channel < gWorld.channels; ++channel) {
        auto *const node = new Node{};
        node->order = params->order, node->destroy = params->destroy, node->process = params->process;
        auto *const mix = reinterpret_cast<isnd::MixNode *>(node->memory);
        params->initialize(mix, params->context, int(channel)); // the mixer ignores the result (0xb1670c leaves a count)
        Ev(*reinterpret_cast<uint32_t *>(node->memory + 0x20)), Ev(*reinterpret_cast<uint32_t *>(node->memory + 0x24));
        Ev(*reinterpret_cast<uint32_t *>(node->memory + 0x28));
        Ev(svcfx::Norm(*reinterpret_cast<uint32_t *>(node->memory + 0x1c)));
        Ev(svcfx::Norm(*reinterpret_cast<uint32_t *>(node->memory + 0x2c)));
        for (unsigned i = 0; i < sizeof(isnd::MixNode); ++i) node->memory[i] = uint8_t(gRng());
        gWorld.nodes.push_back(node);
        if (gOriginal) ++gSeen.nodes;
    }
    return 0;
}
int __cdecl EaRemoveNode(int id, int order)
{
    Note(0xe872e), Ev(uint32_t(id)), Ev(uint32_t(order));
    DestroyNodes(order);
    return Status();
}

clock_t __cdecl StandClock() { return clock_t(gWorld.clock); }
uint32_t __fastcall StandElapsed(const cRZStopwatch *watch) { Note(0x1c9256), Ev(svcfx::Norm(P(watch))); return gWorld.sinceProgress; }
void __fastcall StandRestart(cRZStopwatch *watch) { Note(0x1c95ec), Ev(svcfx::Norm(P(watch))); }

// ---- memory ----

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
// The pools' chunks stay with the pools; the other blocks are counted.
void *__cdecl StandMalloc(uint32_t size)
{
    difftest::NotCounted bookkeeping;
    const bool chunk = size > 100000;
    if (!chunk && Fails()) return nullptr;
    gWorld.mallocs += !chunk, ++gWorld.mallocCalls;
    return std::malloc(size + 1);
}
void __cdecl StandFree(void *block)
{
    difftest::NotCounted bookkeeping;
    gWorld.mallocs -= block != nullptr;
    std::free(block);
}

// ---- fakes ----

void Give(uint32_t out, Obj &object)
{
    ++object.refs;
    void *const given = &object;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &given, sizeof given);
}
uint32_t GetSystemService(Obj *, uint32_t *a)
{
    if (a[0] == 0x23cecba0 && a[1] == cIGZSndSys::kIid && gWorld.system) Give(a[2], F(kSystem));
    else if (a[0] == cGZSndEaRenderer::kServiceId && a[1] == cIGZSndRenderer::kIid && gWorld.renderer) Give(a[2], F(kRenderer));
    else return fuzz::DirtyBool(false, 5);
    return fuzz::DirtyBool(true, 5);
}
uint32_t RendererQuery(Obj *, uint32_t *a)
{
    if (a[0] != cIGZSndEaRenderer::kIid) return fuzz::DirtyBool(false);
    Give(a[1], F(kEaRenderer));
    return fuzz::DirtyBool(true);
}
void PutView(uint32_t out, unsigned from, unsigned count) { std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), gWorld.view + from, 4 * count); }
uint32_t GetListener(Obj *, uint32_t *a) { PutView(a[0], 0, 3), PutView(a[1], 3, 3), PutView(a[2], 6, 3); return 0; }
uint32_t GetPositionB(Obj *, uint32_t *a) { PutView(a[0], 9, 3); return 0; }
uint32_t GetMatrix(Obj *, uint32_t *a) { PutView(a[0], 12, 9); return 0; }
uint32_t GetFactors(Obj *, uint32_t *a) { PutView(a[0], 21, 1), PutView(a[1], 22, 1), PutView(a[2], 23, 1); return 0; }
// The class of a file's extension, as SetNamedValue left it: any name, by its first letter.
uint32_t GetNamedValue(Obj *, uint32_t *a)
{
    const char *const name = reinterpret_cast<const cIGZString *>(uintptr_t(a[0]))->ToChar();
    EvText(name);
    if (!*name) return fuzz::DirtyBool(false);
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = 0x1000u + uint8_t(*name);
    return fuzz::DirtyBool(true);
}
uint32_t CreateInstance(Obj *, uint32_t *a)
{
    if (Fails()) return 0x100;
    if (a[1] == gzsnd::cIGZSndDataSource::kIid) Give(a[2], F(kSourceA + a[0] % 2));
    else if (a[1] == cIGZSndEaFilter::kIid) Give(a[2], gFilter[a[0] % 2]);
    else return 0x100;
    return 0x101;
}
// A source: value[0] the position, value[1] the bytes it has.
uint32_t SourceBool(Obj *, uint32_t *) { return fuzz::DirtyBool(!Fails(), 7); }
uint32_t SourceOpen(Obj *self, uint32_t *)
{
    const bool ok = !Fails();
    if (gOriginal) gSeen.openFailed += !ok;
    self->value[0] = 0;
    return fuzz::DirtyBool(ok, 6);
}
uint32_t SourceName(Obj *, uint32_t *a) { EvText(reinterpret_cast<const char *>(uintptr_t(a[0]))); return 1; }
uint32_t SourceSize(Obj *self, uint32_t *) { return self->value[1]; }
uint32_t SourceRead(Obj *self, uint32_t *a)
{
    uint32_t size = (std::min)(a[1], self->value[1] - self->value[0]);
    if (size > 12 && Draw(4) == 0) size -= 12; // short, by whole frames of every format
    auto *const out = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    for (uint32_t i = 0; i < size; ++i) out[i] = uint8_t((self->value[0] + i) * 167u + (self->value[0] + i) / 251u + self->id);
    self->value[0] += size;
    return size;
}
uint32_t SourceRewind(Obj *self, uint32_t *)
{
    if (gOriginal) ++gSeen.loops;
    self->value[0] = 0;
    return fuzz::DirtyBool(!Fails(), 11);
}
uint32_t SourceFormat(Obj *self, uint32_t *) { return P(&gWorld.format[self - &F(kSourceA)]); }

// Filters: their AddRef and Release count without a log entry.
uint32_t __fastcall QuietAddRef(Obj *self, void *) { return uint32_t(++self->refs); }
uint32_t __fastcall QuietRelease(Obj *self, void *) { return uint32_t(--self->refs); }
uint32_t FilterQuery(Obj *self, uint32_t *a)
{
    if (a[0] != cIGZSndEaFilter::kIid && a[0] != 1) return 0x100;
    Give(a[1], *self);
    return 0x101;
}
uint32_t NoInterface(Obj *, uint32_t *) { return 0x100; }
uint32_t FilterOpen(Obj *, uint32_t *a)
{
    auto *const state = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(*state);
    *state = gRng();
    return 0;
}
uint32_t FilterClose(Obj *, uint32_t *a) { Ev(*reinterpret_cast<uint32_t *>(uintptr_t(a[0]))); return 0; }
uint32_t FilterProcess(Obj *, uint32_t *a)
{
    auto *const in = reinterpret_cast<cIGZSndEaFilterInputStream *>(uintptr_t(a[2]));
    auto *const out = reinterpret_cast<cIGZSndEaFilterOutputStream *>(uintptr_t(a[1]));
    Ev(*reinterpret_cast<uint32_t *>(uintptr_t(a[0]))), Ev(a[3]);
    Ev(Hash(reinterpret_cast<const uint8_t *>(in) + 4, sizeof(isnd::MixNode)));
    Ev(Hash(reinterpret_cast<const uint8_t *>(out) + 4, sizeof(isnd::MixNode)));
    Ev(*reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(out) + 0x20));
    Ev(*reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(out) + 0x24));
    Ev(in->UnidentifiedSlot0(a[3], 1)), Ev(out->UnidentifiedSlot0(2, a[3]));
    return gRng();
}

// Floats of a game's size, with ties: whole and half numbers, so that a sound is often where the listener is.
float SmallFloat(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return 0;
    case 1: return float(int(rng() % 9) - 4) * 0.5f;
    case 2: return float(int(rng() % 20001) - 10000) / 97.0f;
    default: return float(int(rng() % 2001) - 1000) * 3.7f;
    }
}

void SetSource(std::mt19937 &rng, unsigned which)
{
    static const uint32_t kSizes[] = {0, 12, 60, 240, 480, 1200, 0x2000, 0x8000, 70000, 70004, 90000};
    static const uint32_t kRates[] = {8000, 11025, 22050, 44100, 6000, 96000, 1, 0};
    gzsnd::SndDataFormat &format = gWorld.format[which];
    const uint16_t bits[] = {8, 16, 16, 8, 24};
    format = {uint16_t(rng()), uint16_t(1 + rng() % 2), kRates[rng() % 3 ? rng() % 5 : rng() % 8], rng(), uint16_t(rng()), bits[rng() % 5], rng()};
    F(kSourceA + which).value[1] = kSizes[rng() % 4 ? rng() % 6 : rng() % 11];
}

void NewWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 5);
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kFramework;
    static const uint32_t kRates[] = {0, 0, 0, 8, 25};
    gWorld = World{};
    gWorld.system = rng() % 24 != 0, gWorld.renderer = rng() % 24 != 0;
    gWorld.failRate = kRates[rng() % 5];
    gWorld.channels = 1 + rng() % 2;
    gWorld.clock = rng() % 2 ? rng() : 1000;
    for (float &f : gWorld.view) f = SmallFloat(rng);
    if (rng() % 3 == 0) // an unturned listener
        for (unsigned i = 0; i < 9; ++i) gWorld.view[12 + i] = i % 4 == 0;
    for (unsigned i = 21; i < 24; ++i) gWorld.view[i] = float(rng() % 9) * 0.25f;

    F(kFramework).Set(3, "ddx", 0, &CreateInstance); // it is the COM director's framework too
    F(kFramework).Set(5, "ddx", 0, &GetSystemService); // out: the static or a local
    Obj &system = F(kSystem);
    system.Set(24, "xx", 0, &GetNamedValue); // the text is logged
    system.Set(30, "pd", 1);
    system.Set(31, "p", 1);
    F(kRenderer).Set(0, "dx", 0, &RendererQuery);
    Obj &ea = F(kEaRenderer);
    ea.Set(8, "x", 0, &GetMatrix);
    ea.Set(10, "xxx", 0, &GetFactors);
    ea.Set(23, "x", 0, &GetPositionB);
    ea.Set(24, "xxx", 0, &GetListener);
    for (unsigned i = 0; i < 2; ++i) {
        Obj &source = F(kSourceA + i);
        source.Set(4, "x", 0, &SourceName); // the text is logged
        source.Set(6, "", 0, &SourceOpen);
        source.Set(7, "", 0, &SourceBool);
        source.Set(9, "", 0, &SourceSize);
        source.Set(10, "xd", 0, &SourceRead); // into the packet
        source.Set(11, "", 0, &SourceRewind);
        source.Set(12, "", 0, &SourceFormat);
        SetSource(rng, i);
        F(kFunctionA + i).Set(3, "p", 0x55);
        gFilter[i].Reset(300 + i);
        gFilter[i].table[1] = reinterpret_cast<void *>(&QuietAddRef);
        gFilter[i].table[2] = reinterpret_cast<void *>(&QuietRelease);
        gFilter[i].Set(0, "dx", 0, &FilterQuery);
        gFilter[i].Set(3, "x", 0, &FilterOpen);
        gFilter[i].Set(4, "x", 0, &FilterClose);
        gFilter[i].Set(5, "xxxd", 0, &FilterProcess);
        svcfx::AddRange(&gFilter[i], sizeof(Obj), kFilterTag + i * 0x10000);
    }
    F(kPlain).Set(0, "dx", 0, &NoInterface);
    *GameAddress<void *>(0x10c9378) = &F(kFramework);
    // The original's shared services; ours are in Services().
    std::memset(GameAddress<void>(0x10fac40), 0, 4);
    std::memset(GameAddress<void>(0x10fac48), 0, 8);
}

// ---- the sound ----

template <class Ret, class... A> Ret Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<Ret(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}
template <class... A> void Answer(Blob &b, void *face, unsigned slot, A... a) // of a bool slot
{
    const bool answer = Slot<bool>(face, slot, a...);
    difftest::NotCounted bookkeeping;
    b.push_back(answer);
}
uint8_t *At(void *object, uint32_t offset) { return static_cast<uint8_t *>(object) + offset; }
uint32_t Word(const void *object, uint32_t offset) { return shape::Word(object, offset); }

const uint32_t kFaces[9] = {0, 4, 8, 0xc, 0x10, 0x14, 0x18, 0x1b0, 0x1b4};
constexpr uint32_t kUpdateFace = 4, kHolder = 8, kEffects = 0xc, kElapsed = 0x10, kStreamed = 0x14, kCompletion = 0x18,
                   kPlace = 0x1b0, kExtent = 0x1b4;
constexpr uint32_t kSize = 0x1b0, kSize3d = 0x220;
// What the original's constructors leave as the memory was: ours zeroes the fields (DEVIATION(init)).
const uint32_t kUnwritten[][2] = {{0xc4, 4}, {0xec, 4}, {0x13c, 4}, {0x15c, 4}, {0x1ac, 4}, {0x1b8, 0x48}, {0x21a, 6}};

struct Case {
    uint32_t seed;
    bool is3d, factory;
};

void *Build(difftest::Context &ctx, const Case &c, bool ours)
{
    const uint32_t size = c.is3d ? kSize3d : kSize;
    void *object;
    if (c.factory) {
        if (ours) object = c.is3d ? cGZSndEa3d::Create() : cGZSndEa::Create();
        else object = ctx.Original<void *(__cdecl *)()>(c.is3d ? 0xb12bb4 : 0xb12bcd)();
    } else {
        object = ::operator new(size);
        std::memset(object, 0xc5, size);
        if (!ours) ctx.Original<void *(__thiscall *)(void *)>(c.is3d ? 0xb155a8 : 0xb13e57)(object);
        else if (c.is3d) ::new (object) cGZSndEa3d;
        else ::new (object) cGZSndEa;
    }
    for (const auto &u : kUnwritten)
        if (u[0] < size) std::memset(At(object, u[0]), 0xc5, u[1]);
    return object;
}

void DumpLock(Blob &b, const uint8_t *lock)
{
    b.push_back(Word(lock, 0));
    b.push_back(*reinterpret_cast<const uint32_t *>(uintptr_t(Word(lock, 4)) + 0x18)); // the lock count
}
// A std::list of packets.
void DumpPackets(Blob &b, const uint8_t *list)
{
    const uint32_t head = Word(list, 0);
    b.push_back(Word(list, 4));
    const auto next = [](uint32_t node) { return *reinterpret_cast<const uint32_t *>(uintptr_t(node)); };
    for (uint32_t node = next(head); node != head; node = next(node)) {
        const auto *const packet = reinterpret_cast<const uint8_t *>(uintptr_t(*reinterpret_cast<const uint32_t *>(uintptr_t(node) + 8)));
        const uint32_t data = Word(packet, 8);
        b.push_back(Word(packet, 0)); // the table
        b.push_back(Word(packet, 4)); // the count
        b.push_back(Slot<uint32_t>(const_cast<uint8_t *>(packet), 1)); // counted by its own functions, up and down again
        b.push_back(Slot<uint32_t>(const_cast<uint8_t *>(packet), 2));
        b.push_back(Word(packet, 0xc) - data);
        b.push_back(Word(packet, 0x10));
        b.push_back(Word(packet, 0x14));
        b.push_back(Hash(reinterpret_cast<const void *>(uintptr_t(data)), Word(packet, 0x14)));
        if (gOriginal) gSeen.largeBlock += Word(packet, 0x10) == 0x8000, gSeen.smallBlock += Word(packet, 0x10) == 0x2000;
    }
}

void Dump(Blob &b, void *object, bool is3d, bool ours)
{
    const auto *const m = static_cast<const uint8_t *>(object);
    for (unsigned f = 0; f < (is3d ? 9u : 7u); ++f) b.push_back(Word(m, kFaces[f])); // vtable pairs
    for (uint32_t off = 0x1c; off < 0xc8; off += 4) b.push_back(Word(m, off));
    DumpLock(b, m + 0xc8);
    b.push_back(Word(m, 0xd4) - Word(m, 0xd0));
    DumpPackets(b, m + 0xdc);
    DumpPackets(b, m + 0xe4);
    for (uint32_t off = 0xec; off < 0x100; off += 4) b.push_back(Word(m, off));
    b.push_back(svcfx::Norm(Word(m, 0x100)));
    for (uint32_t off = 0x104; off < 0x114; off += 4) b.push_back(Word(m, off));
    b.push_back(Word(m, 0x114));
    const char *const name = reinterpret_cast<const cIGZString *>(m + 0x114)->ToChar();
    b.push_back(uint32_t(std::strlen(name))), b.push_back(Hash(name, std::strlen(name)));
    for (uint32_t off = 0x134; off < 0x154; off += 4) b.push_back(Word(m, off));
    b.push_back(svcfx::Norm(Word(m, 0x154)));
    for (uint32_t off = 0x158; off < 0x170; off += 4) b.push_back(Word(m, off));
    b.push_back(Word(m, 0x170)), b.push_back(Word(m, 0x178)); // the filters: load factor, how many
    DumpLock(b, m + 0x190);
    for (uint32_t off = 0x198; off < 0x1b0; off += 4) b.push_back(Word(m, off));
    if (is3d)
        for (uint32_t off = 0x1b8; off < 0x220; off += 4) b.push_back(Word(m, off));

    if (ours) {
        cGZSndEa::SharedServices &services = cGZSndEa::Services();
        b.push_back(uint32_t(services.users));
        b.push_back(svcfx::Norm(P(services.system.Get()))), b.push_back(svcfx::Norm(P(services.renderer.Get())));
    } else {
        b.push_back(*GameAddress<uint32_t>(0x10fac40));
        b.push_back(svcfx::Norm(*GameAddress<uint32_t>(0x10fac48))), b.push_back(svcfx::Norm(*GameAddress<uint32_t>(0x10fac4c)));
    }
    b.push_back(gWorld.mallocs);
}

// ---- operations ----

struct Op {
    unsigned kind;
    uint32_t a, c;
};
enum Kind : unsigned {
    kInit, kPlay, kUpdate, kMixer, kNewSource, kState, kSetting, kGetters, kApply, kEffect, kFilter, kNames, kUnknown, kCount,
    kCompletionFunction, kStream, kFade, kPlace3d, kExtent3d, kWorld, kShutdown, kKinds
};

std::vector<Op> MakeOps(uint32_t seed)
{
    std::mt19937 rng(seed * 31 + 11);
    std::vector<Op> ops;
    if (rng() % 8) ops.push_back({kNewSource, rng(), rng()});
    if (rng() % 2) ops.push_back({kInit, rng(), 0});
    if (rng() % 3) ops.push_back({kPlay, rng(), rng()});
    const unsigned n = 10 + rng() % 45;
    // Playing, updating and the mixer's answers come most often.
    for (unsigned i = 0; i < n; ++i)
        ops.push_back({rng() % 3 ? rng() % 10 < 2 ? unsigned(kPlay) : rng() % 2 ? unsigned(kUpdate) : unsigned(kMixer) : rng() % kKinds, rng(), rng()});
    return ops;
}

uint32_t PickLevel(uint32_t c)
{
    static const uint32_t kLevels[] = {0, 1, 0x1ff, 0x200, 0x201, 0x3ff, 0x400, 0x401, 0xffffffff, 0x80000000u};
    return c % 3 ? c / 3 % 0x401 : kLevels[c / 3 % 10];
}
uint32_t PickPitch(uint32_t c)
{
    static const uint32_t kPitches[] = {0, 999, 1000, 1001, 99999, 100000, 100001, 0xffffffff};
    return c % 3 ? 4000 + c / 3 % 60000 : kPitches[c / 3 % 8];
}
uint32_t PickOrder(uint32_t c)
{
    static const uint32_t kOrders[] = {0, 1, 0x27, 0x28, 0x29, 0x50, 0xc8, 0xf0, 0xf1, 0x118, 7, 0x140};
    return kOrders[c % 12];
}

// The queries every face answers.
const uint32_t kIids[] = {1, 0x206077d2, 0x5b34f0af, 0x09d002d2, 0x4b79c1a9, 0xec3a1141, 0x0c60e969, 0xe9d00a9a,
                          0x306077d2, 0x6b0446eb, 0, 0x206077d3, 0x0b79c113};

bool gStop; // the original is left in a state where nothing may follow (see the file comment)

void RunOp(Blob &b, void *object, const Op &op, const Case &c, uint32_t opSeed)
{
    std::mt19937 rng(opSeed);
    const uint32_t a = op.a, x = op.c;
    const auto log = [&](uint32_t word) {
        difftest::NotCounted bookkeeping;
        b.push_back(word);
    };
    const bool playing = Word(object, 0x134) & 2;
    switch (op.kind) {
    case kInit: {
        const bool ok = Slot<bool>(object, 3);
        log(ok);
        gStop = !ok;
        break;
    }
    case kPlay: {
        const uint32_t looping = a / 4 % 3 == 0 ? 0xabcdef00u : a / 4 % 3 == 1 ? 1 : 0xff00ff80u;
        const bool initialised = Word(object, 0x134) & 0x10;
        gWorld.voiceMade = false;
        const bool ok = Slot<bool>(object, 6, PickLevel(x), looping, a / 16 % 5);
        log(ok);
        const bool noServices = !(Word(object, 0x134) & 0x10), noPacket = !ok && gWorld.voiceMade;
        gStop = noServices || noPacket;
        if (gOriginal) {
            gSeen.noServices += !initialised && noServices, gSeen.noPacket += noPacket;
            if (ok) ++(Word(object, 0x104) == 1 ? gSeen.streamed : gSeen.whole);
        }
        break;
    }
    case kUpdate: {
        for (uint32_t i = 0; i <= a % 6; ++i) {
            if (!(Word(object, 0x134) & 2)) break; // the system updates only a sound that plays
            // Finish, inside, can only be the last to let the sound go when the owner has: not here.
            Slot<void>(At(object, kUpdateFace), 3, x);
            if (gOriginal) gSeen.ended += !(Word(object, 0x134) & 2);
        }
        break;
    }
    case kMixer: {
        if (!playing || !gWorld.released) break;
        if (a % 3 == 0) gWorld.played(int(x % 5), int(x >> 8 & 0xffff) * (x % 7 ? 1 : 4096), gWorld.context);
        const uint32_t releases = a / 3 % 4;
        for (uint32_t i = 0; i < releases && !gWorld.submitted.empty(); ++i) {
            const size_t at = x % 6 ? 0 : (std::min)(size_t(1), gWorld.submitted.size() - 1);
            const uint8_t *const samples = x % 31 ? gWorld.submitted[at] : nullptr; // unknown ones take them all back
            {
                difftest::NotCounted bookkeeping;
                gWorld.submitted.erase(gWorld.submitted.begin(), samples ? gWorld.submitted.begin() + ptrdiff_t(at) + 1 : gWorld.submitted.end());
            }
            gWorld.released(samples, gWorld.context);
        }
        if (!gWorld.nodes.empty() && a % 2) { // a filter's turn
            const auto *const node = gWorld.nodes[x % gWorld.nodes.size()];
            auto *const out = reinterpret_cast<float *>(uintptr_t(0x1230));
            log(uint32_t(node->process(reinterpret_cast<isnd::MixNode *>(const_cast<uint8_t *>(node->memory)), int(x % 500), nullptr, out, 1)));
        }
        break;
    }
    case kNewSource: { // a null one only where there is none (see the file comment)
        Obj *source = &F(kSourceA + a % 2);
        if (a % 7 == 0 && !Word(object, 0x100)) source = nullptr;
        else if (P(source) != Word(object, 0x100)) SetSource(rng, a % 2);
        Answer(b, At(object, kHolder), 3, static_cast<void *>(source), source ? 1 + x % 3 : 2u);
        log(svcfx::Norm(Slot<uint32_t>(At(object, kHolder), 4)));
        break;
    }
    case kState:
        switch (a % 10) {
        case 0: Answer(b, object, 8); break;  // Stop
        case 1: Answer(b, object, 9); break;  // Finish
        case 2: Answer(b, object, 10); break; // the second Stop
        case 3: Answer(b, object, 14); break; // Load
        case 4: Answer(b, object, 15); break; // Unload
        case 5: case 6: Answer(b, object, 17, x); break; // Pause
        default: Answer(b, object, 18); break; // Resume
        }
        Answer(b, object, 19), Answer(b, object, 16), Answer(b, object, 7);
        break;
    case kSetting:
        switch (a % 5) {
        case 0: Answer(b, object, 21, PickLevel(x)); break;
        case 1: Answer(b, object, 25, PickLevel(x)); break;
        case 2: Answer(b, object, 27, PickPitch(x)); break;
        case 3: Slot<void>(object, 13, x); break;
        default: Slot<void>(object, 32, x); break;
        }
        break;
    case kGetters: {
        Answer(b, object, 5, x, a, x, a);
        for (unsigned slot : {11u, 12u, 20u, 24u, 26u, 28u, 31u}) log(Slot<uint32_t>(object, slot));
        Answer(b, object, 23), Answer(b, object, 29, x, a), Answer(b, object, 30, x, a);
        static const uint32_t kSince[] = {0, 999, 1000, 99999, 100000, 101000, 5000000};
        gWorld.sinceProgress = kSince[x % 7];
        uint32_t elapsed = 0x5e5e5e5e;
        Answer(b, At(object, kElapsed), 3, static_cast<void *>(&elapsed));
        log(elapsed);
        if (gOriginal) gSeen.elapsedCapped += elapsed && gWorld.sinceProgress >= 101000;
        break;
    }
    case kApply:
        switch (a % 10) {
        case 0:
            if (!c.is3d || Word(object, 0x134) & 0x10) Slot<void>(object, 38); // the 3D one asks the renderer
            break;
        case 1: Answer(b, object, 39, PickPitch(x)); break;
        case 2: Answer(b, object, 40, PickLevel(x)); break;
        case 3: Answer(b, object, 41, PickLevel(x)); break;
        case 4: Answer(b, object, 42, PickLevel(x), int32_t(x % 5000) - 50); break;
        case 5: Answer(b, object, 43, float(x % 101) / 100.0f); break;
        case 6: Answer(b, object, 44, float(x % 101) / 100.0f); break;
        case 7: Answer(b, object, 45, x); break;
        case 8: Answer(b, object, 46, x); break;
        default: Answer(b, object, 47, 0.25f + float(x % 32) * 0.25f); break;
        }
        break;
    case kEffect: {
        void *const effects = At(object, kEffects);
        switch (a % 5) {
        case 0: Answer(b, effects, 3, float(x % 101) / 100.0f); break;
        case 1: Answer(b, effects, 4, float(x % 101) / 100.0f); break;
        case 2: Answer(b, effects, 5, x % 0x10001); break;
        case 3: Answer(b, effects, 6, x % 0x10001); break;
        default: Answer(b, effects, 7, 0.25f + float(x % 32) * 0.25f); break;
        }
        break;
    }
    case kFilter: {
        void *const effects = At(object, kEffects);
        const uint32_t order = PickOrder(x);
        switch (a % 6) {
        case 0: case 1: Answer(b, effects, 9, static_cast<void *>(&gFilter[a / 6 % 2]), order); break;
        case 2: Answer(b, effects, 8, a, order); break;
        case 3: Answer(b, effects, 9, static_cast<void *>(a & 64 ? &F(kPlain) : nullptr), order); break;
        case 4: Answer(b, effects, 10, order); break;
        default: {
            void *out = &out;
            if (a & 64) {
                Answer(b, effects, 11, order, a & 128 ? cIGZSndEaFilter::kIid : 5u, &out);
                log(svcfx::Norm(P(out)));
                if (out) --static_cast<Obj *>(out)->refs;
            } else {
                Answer(b, effects, 11, order, 1u, static_cast<void **>(nullptr));
            }
            break;
        }
        }
        break;
    }
    case kNames: {
        static const char *const kFiles[] = {"a.wav", "C:\\dir.x\\a_long_file_name_of_a_sound.Xa", "none", "", "x.mp3", "deep/b.UTK"};
        const char *const file = kFiles[x % 6];
        cRZString text(file);
        switch (a % 4) {
        case 0: Answer(b, object, 33, P(static_cast<cIGZString *>(&text))); break;
        case 1: {
            cRZString out("before");
            Answer(b, object, 34, static_cast<void *>(static_cast<cIGZString *>(&out)));
            log(Hash(out.ToChar(), std::strlen(out.ToChar())));
            break;
        }
        case 2: Answer(b, object, 35, file, a, 1 + a % 2); break;
        default: Answer(b, object, 36, static_cast<void *>(static_cast<cIGZString *>(&text)), 1 + a % 2); break;
        }
        break;
    }
    case kUnknown: { // QueryInterface on a face, AddRef and Release through others
        const unsigned faces = c.is3d ? 9 : 7;
        void *out = &out;
        const bool ok = Slot<bool>(At(object, kFaces[a % faces]), 0, kIids[x % std::size(kIids)], &out);
        log(ok), log(out == &out ? ~0u : svcfx::Norm(P(out)));
        log(Slot<uint32_t>(At(object, kFaces[a / 16 % faces]), 1));
        log(Slot<uint32_t>(At(object, kFaces[a / 256 % faces]), 2));
        if (ok) log(Slot<uint32_t>(out, 2));
        break;
    }
    case kCount: { // the count at its edges, then back
        static const uint32_t kCounts[] = {1, 0x7fffffff, 0xfffffffe, 0x80000000u};
        auto &count = *reinterpret_cast<uint32_t *>(At(object, 0x10c));
        const uint32_t saved = count;
        count = kCounts[a % 4];
        log(Slot<uint32_t>(object, 1)), log(Slot<uint32_t>(object, 2)), log(count);
        count = saved;
        break;
    }
    case kCompletionFunction:
        if (a % 4 == 0) Answer(b, At(object, kCompletion), 4);
        else Answer(b, At(object, kCompletion), 3, static_cast<void *>(a % 4 == 1 ? nullptr : &F(kFunctionA + a % 2)));
        log(Slot<uint32_t>(At(object, kCompletion), 5));
        break;
    case kStream: {
        static const uint32_t kPacketSizes[] = {12, 60, 240, 0x2000, 0x8000, 1200};
        Slot<void>(At(object, kStreamed), 3, kPacketSizes[a % 6]);
        static const float kAhead[] = {0, 1, 2.75f, 16, 9, 3};
        Slot<void>(At(object, kStreamed), 4, kAhead[x % 6]);
        break;
    }
    case kFade: {
        const uint32_t to = a % 2 ? 0xffffffffu : PickLevel(x);
        Answer(b, object, 22, PickLevel(a / 2), to, x % 3 ? x % 4000 : 0, a);
        if (gOriginal) gSeen.stopAfterFade += Word(object, 0x134) >> 3 & 1;
        Answer(b, object, 23);
        gWorld.clock += a / 4 % 3000;
        Answer(b, object, 23);
        if (a % 5 == 0) {
            gWorld.over = true;
            if (gOriginal) gSeen.fadedOver += Word(object, 0x134) >> 3 & 1;
        }
        break;
    }
    case kPlace3d: {
        if (!c.is3d) break;
        void *const place = At(object, kPlace);
        float out[6];
        for (float &f : out) f = -77;
        const auto put = [&](unsigned i) { return x >> i & 1 ? &out[i] : nullptr; };
        const bool here = a / 16 % 4 == 0;
        const float at[6] = {here ? gWorld.view[0] : SmallFloat(rng), here ? gWorld.view[1] : SmallFloat(rng),
                             here ? gWorld.view[2] : SmallFloat(rng), SmallFloat(rng), SmallFloat(rng), SmallFloat(rng)};
        static const float kDistances[] = {1, 2, 0.5f, 10, 40, 1000, 0};
        switch (a % 13) {
        case 0: log(svcfx::Norm(Slot<uint32_t>(place, 3))); break;
        case 1: Slot<void>(place, 4, put(0), put(1), put(2)); break;
        case 2: case 3: case 4: Answer(b, place, 5, at[0], at[1], at[2]); break;
        case 5: // z last: seen when y goes to the same place
            if (x & 64) Answer(b, place, 7, at[3], at[4], at[5]);
            Slot<void>(place, 6, put(0), put(1), x & 64 ? put(1) : put(2));
            break;
        case 6: Answer(b, place, 7, at[3], at[4], at[5]); break;
        case 7: // the position first (0xb15701), then the velocity (0xb15725): seen when both go to one place
            if (x & 64) Answer(b, place, 7, at[3], at[4], at[5]);
            Slot<void>(place, 8, put(0), put(1), put(2), x & 64 ? put(0) : put(3), put(4), put(5));
            break;
        case 8: Answer(b, place, 9, at[0], at[1], at[2], at[3], at[4], at[5]); break;
        case 9: Slot<void>(place, 10, put(0)); break;
        case 10: Slot<void>(place, 11, put(0)), Slot<void>(place, 13, put(1)); break;
        case 11: Answer(b, place, 12, kDistances[x % 7]), Answer(b, place, 14, kDistances[x / 7 % 7] * 20); break;
        // The callers' bool, with junk above it (0xb15972 keeps the byte as it is).
        default: Answer(b, place, 15, (x & 0xffffff00u) | (x & 1)), Answer(b, place, 16); break;
        }
        for (float f : out) log(Bits(f));
        break;
    }
    case kExtent3d: {
        if (!c.is3d) break;
        void *const extent = At(object, kExtent);
        float out[3] = {-7, -7, -7};
        const float size[3] = {float(x % 5) * 0.5f, float(x / 5 % 5) * 0.3f, float(x / 25 % 5) * 0.1f};
        switch (a % 5) {
        case 0: Slot<void>(extent, 3); break;
        case 1: Slot<void>(extent, 4, size[0], size[1], size[2]); break;
        case 2: Slot<void>(extent, 5, &out[0], &out[1], &out[2]); break;
        case 3: Slot<void>(extent, 6, size[1]); break;
        default: Slot<void>(extent, 7, &out[0]); break;
        }
        for (float f : out) log(Bits(f));
        break;
    }
    case kWorld:
        if (a % 3 == 0) gWorld.over = true; // until the next PlayPackets
        for (unsigned i = 0; i < 12; ++i)
            if (a >> (4 + i) & 1) gWorld.view[i] = SmallFloat(rng);
        break;
    default: Answer(b, object, 4); break; // Shutdown
    }
}

// The stand-ins, and the image's cells. (The vtable pairs are in tests/vt_pairs.cpp.)
struct Patches {
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)}, gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::StandIn malloc_{0x1be3b0, &RZMemory::Malloc, &StandMalloc}, free_{0x1be3a1, &RZMemory::Free, &StandFree};
    shape::StandIn p1{0xe7362, &isnd::EnterCritical, &EaEnter}, p2{0xe7370, &isnd::LeaveCritical, &EaLeave};
    shape::StandIn p3{0xe78fe, &isnd::PacketPlayerSize, &EaPlayerSize}, p4{0xe7912, &isnd::CreatePacketPlayer, &EaCreatePlayer};
    shape::StandIn p5{0xe7e03, &isnd::ReleasePacketPlayer, &EaReleasePlayer}, p6{0xe8411, &isnd::DefaultPacketSound, &EaDefaultSound};
    shape::StandIn p7{0xe83ce, &isnd::DefaultPacketControls, &EaDefaultControls}, p8{0xe79ae, &isnd::PlayPackets, &EaPlayPackets};
    shape::StandIn p9{0xe7cef, &isnd::SubmitPacket, &EaSubmit}, p10{0xe8014, &isnd::StopPackets, &EaStop};
    shape::StandIn p11{0xe806b, &isnd::FadeVoice, &EaFade}, p12{0xe8172, &isnd::SetVoiceVolume, &EaSetVolume};
    shape::StandIn p13{0xe8375, &isnd::GetVoiceVolume, &EaGetVolume}, p14{0xe823a, &isnd::SetVoiceAzimuth, &EaAzimuth};
    shape::StandIn p15{0xe82d1, &isnd::SetVoicePitch, &EaPitch}, p16{0xe8354, &isnd::IsVoiceOver, &EaIsOver};
    shape::StandIn p17{0xe83bd, &isnd::GetOutputDelay, &EaDelay}, p18{0xe845e, &isnd::SetVoiceDryLevel, &EaDry};
    shape::StandIn p19{0xe84fc, &isnd::SetVoiceSend, &EaSend}, p20{0xe85af, &isnd::SetVoiceTempo, &EaTempo};
    shape::StandIn p21{0xe862f, &isnd::SetVoiceLowpass, &EaLowpass}, p22{0xe8684, &isnd::SetVoiceHighpass, &EaHighpass};
    shape::StandIn p23{0xe86d9, &isnd::AddVoiceNode, &EaAddNode}, p24{0xe872e, &isnd::RemoveVoiceNode, &EaRemoveNode};
    shape::StandIn p25{0x1ba00b, &std::clock, &StandClock};
    shape::StandIn p26{0x1c9256, &cRZStopwatch::Elapsed, &StandElapsed}, p27{0x1c95ec, &cRZStopwatch::Restart, &StandRestart};

    Patches()
    {
        globals.SetWord(0x10c9378, 0);
        // cRZFileName's constructor completes a relative path with these. They only read.
        for (const char *import : {"GetCurrentDirectoryW", "GetDriveTypeW", "GetFullPathNameW"})
            globals.Set(impfx::FindImport(import), reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("kernel32.dll"), import)));
        for (uint32_t cell : {0x10fac40u, 0x10fac48u, 0x10fac4cu, 0x10fac80u, 0x10fac84u}) globals.SetWord(cell, 0);
        // What the image's start-up builds for the packets: the two pools and their lock (left behind, with their chunks).
        ::new (GameAddress<void>(0x10fac80)) cRZCriticalSection;
        for (uint32_t pool : {0x1074decu, 0x1074dfcu})
            for (uint32_t off = 0; off < 0x10; off += 4) globals.SetWord(pool + off, 0);
        GameAddress<wingrid::Pool>(0x1074dec)->Construct(0x8000);
        GameAddress<wingrid::Pool>(0x1074dfc)->Construct(0x2000);
    }
};

// The end: the owner lets the sound go, or the deleting destructor is called.
void EndOp(Blob &b, void *object, const Case &c)
{
    const auto log = [&](uint32_t word) {
        difftest::NotCounted bookkeeping;
        b.push_back(word);
    };
    const bool playing = Word(object, 0x134) & 2;
    if (!playing && c.seed % 5 == 0) {
        const uint32_t flags = c.seed / 5 % 2;
        log(svcfx::Norm(Slot<uint32_t>(object, 37, flags)));
        if (!flags) ::operator delete(object);
        return;
    }
    // Shut down after its voice ended and before an Update saw that: only one that is initialised can finish.
    if (playing && !(Word(object, 0x134) & 0x10)) {
        Answer(b, object, 3);
        if (gOriginal) ++gSeen.shutDownEnded;
    }
    log(Slot<uint32_t>(At(object, kFaces[c.seed % 7]), 2)); // deleted here unless it plays
    if (!playing) return;
    if (gOriginal) ++gSeen.deletedInFinish;
    Answer(b, object, 9); // Play's reference is the last
}

} // namespace snd_ea_test

using namespace snd_ea_test;

DIFF_TEST(SndEa_Run, 0xb13e57)
{
    // Also reached (see the file comment). Both classes: 0xb12bcd, 0xb14026, 0xb140ee, 0xb146c1, 0xb14128, 0xb14787, 0xb142c5,
    // 0xb14a8d, 0xb145c4, 0xb14392, 0xb14b10, 0xb143d2, 0xb1445e, 0xb14b32, 0xb14387, 0xb14580, 0xb14b90, 0xb1436b, 0xb14284,
    // 0xb14a5f, 0xb14169, 0xb14337, 0xb148ca, 0xb14888, 0xb1427f, 0xb148b6, 0xb14266, 0xb14a16, 0xb148f8, 0xb14e2e, 0xb14d05,
    // 0xb14d77, 0xb14dc8, 0xb14c90, 0xb165a4, 0xb165e4, 0xb16627, 0xb16574, 0xb16657, 0xb14bcb, 0xb1481c, 0xb1647c, 0xb164bd,
    // 0xb164fe, 0xb16447, 0xb16533, 0xb16126, 0xb16195, 0xb163b0, 0xb16321, 0xb141e1, 0xb147e2, 0xb147f1, 0xb14b15; the helpers
    // 0xb14379, 0xb143c7, 0xb16694, 0xb14ec9, 0xb15038, 0xb1507e, 0xb1543b, 0xb15267, 0xb1536c, 0xb153b8, 0xb15420, 0xb15204,
    // 0xb151ea, 0xb14f77, 0xb141d3, 0xb14110, 0xb1456d, 0xb1457b, 0xb152f4, 0xb162aa, 0xb1670c, 0xb166bc, 0xb16740, 0xb1675d,
    // 0xb16778, 0xb167a3, 0xb167aa; the packet 0xb15ec3, 0xb15edd, 0xb15ee8, 0xb1602d, 0xb16052, 0xb15f07, 0xb15fb5. 3D:
    // 0xb12bb4, 0xb155a8, 0xb15637, 0xb15680, 0xb15817, 0xb15eac, 0xb15e8e, 0xb15a58, 0xb156ed, 0xb15781, 0xb159a6, 0xb157ed,
    // 0xb159ec, 0xb156f4, 0xb15901, 0xb15771, 0xb15992, 0xb15761, 0xb1597e, 0xb15972, 0xb15a16, 0xb1594a, 0xb15743, 0xb159d0,
    // 0xb157ab, 0xb15a83, 0xb15aea. 0xb1425f, 0xb167b1, 0xb167d0; folded with other classes' 0x15e580, 0x9517c1,
    // 0x758889. The other faces' QueryInterface, AddRef and Release, through each face: 0xb14139, 0xb14141, 0xb14149,
    // 0xb14151, 0xb14159, 0xb14161, 0xb14757, 0xb1475f, 0xb14767, 0xb1476f, 0xb14777, 0xb1477f, 0xb147b2, 0xb147ba,
    // 0xb147c2, 0xb147ca, 0xb147d2, 0xb147da, 0xb156a2, 0xb156a7, 0xb156af, 0xb156b7, 0xb156bf, 0xb156c7, 0xb156cf,
    // 0xb156da, 0xb156e5, 0xb15870, 0xb15878, 0xb15880, 0xb15888, 0xb15890, 0xb15898, 0xb158a3, 0xb158ae, 0xb158b6,
    // 0xb158bb, 0xb158c3, 0xb158cb, 0xb158d3, 0xb158db, 0xb158e3, 0xb158ee, 0xb158f9.
    gSeen = {};
    const testhelp::AtexitRedirect atexitCalls(ctx);
    Patches patches;
    cGZSndEa::Services(); // made once and kept, as the packets' pools and their lock are: not a leak of the first sound
    for (const uint32_t size : {0x8000u, 0x2000u}) {
        auto *const packet = new cGZSndEaPacket;
        packet->AddRef();
        packet->SetSize(size);
        packet->Release();
    }
    for (const uint32_t seed : fuzz::Seeds(4000, 1)) {
        const Case c{seed, seed % 2 != 0, seed % 7 == 0};
        const std::vector<Op> ops = MakeOps(seed);
        std::vector<Blob> results[2];
        for (int side = 0; side < 2; ++side) {
            gOriginal = side == 0;
            NewWorld(seed);
            gStop = false;
            const difftest::AllocationCounter heap;
            void *const object = Build(ctx, c, side == 1);
            svcfx::AddRange(object, c.is3d ? kSize3d : kSize, kTag);
            Slot<uint32_t>(object, 1); // the owner's reference
            for (size_t i = 0; i <= ops.size(); ++i) {
                Blob b;
                {
                    difftest::NotCounted bookkeeping;
                    b.reserve(400);
                }
                const uint32_t opSeed = seed * 1000 + uint32_t(i) + 17;
                gRng.seed(opSeed);
                const bool last = i == ops.size() || gStop;
                if (svcfx::gTrace) std::fprintf(stderr, "seed %u side %d op %u kind %u\n", seed, side, unsigned(i), last ? 99 : ops[i].kind);
                if (!last) {
                    RunOp(b, object, ops[i], c, opSeed);
                    difftest::NotCounted bookkeeping;
                    if (!gStop) Dump(b, object, c.is3d, side == 1);
                } else {
                    EndOp(b, object, c);
                }
                difftest::NotCounted bookkeeping;
                if (!gStop) {
                    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                    svcfx::CaptureFakes(b, kValueKinds);
                }
                svcfx::gEv.clear();
                results[side].push_back(std::move(b));
                if (last) break;
            }
            // Ours gives everything back; of the original's only what is compared above.
            if (side == 1 && (heap.Blocks() || gWorld.mallocs || gWorld.players || gFilter[0].refs != 1000 || gFilter[1].refs != 1000 ||
                              cGZSndEa::Services().users || cGZSndEa::Services().system || cGZSndEa::Services().renderer)) {
                ctx.Fail("SndEa_Run seed %u: ours leaves %lld heap blocks, %u of a packet, %d players, filter counts %d %d, %d users", seed,
                         heap.Blocks(), gWorld.mallocs, gWorld.players, gFilter[0].refs - 1000, gFilter[1].refs - 1000, cGZSndEa::Services().users);
                return;
            }
        }
        if (results[0].size() != results[1].size()) return ctx.Fail("SndEa_Run seed %u: %u operations ran, ours %u", seed, unsigned(results[0].size()), unsigned(results[1].size()));
        for (size_t i = 0; i < results[0].size(); ++i) {
            if (svcfx::Same(ctx, results[0][i], results[1][i], "SndEa_Run", seed)) continue;
            ctx.Fail("  at op %u of %u (kind %u)", unsigned(i), unsigned(ops.size()), i < ops.size() ? ops[i].kind : 99u);
            return;
        }
    }
    fuzz::RequireOccurred(ctx, "a streamed sound played", gSeen.streamed, 50);
    fuzz::RequireOccurred(ctx, "a whole sound played", gSeen.whole, 50);
    fuzz::RequireOccurred(ctx, "a 16-bit stereo packet was split", gSeen.stereoSplit, 50);
    fuzz::RequireOccurred(ctx, "an 8-bit stereo packet was submitted", gSeen.madeSigned, 20);
    fuzz::RequireOccurred(ctx, "a sound ended by itself", gSeen.ended, 20);
    fuzz::RequireOccurred(ctx, "a looping stream was rewound", gSeen.loops, 20);
    fuzz::RequireOccurred(ctx, "a fade that stops the sound", gSeen.stopAfterFade, 20);
    fuzz::RequireOccurred(ctx, "such a fade was over", gSeen.fadedOver, 3);
    fuzz::RequireOccurred(ctx, "a filter's node was built", gSeen.nodes, 20);
    fuzz::RequireOccurred(ctx, "a sound where the listener is", gSeen.atListener, 10);
    fuzz::RequireOccurred(ctx, "Finish let the last reference go", gSeen.deletedInFinish, 10);
    fuzz::RequireOccurred(ctx, "a packet of the large pool", gSeen.largeBlock, 5);
    fuzz::RequireOccurred(ctx, "a packet of the small pool", gSeen.smallBlock, 5);
    fuzz::RequireOccurred(ctx, "a sound without services", gSeen.noServices, 10);
    fuzz::RequireOccurred(ctx, "a sound without a first packet", gSeen.noPacket, 5);
    fuzz::RequireOccurred(ctx, "a sound was shut down between its end and the next Update", gSeen.shutDownEnded, 3);
    fuzz::RequireOccurred(ctx, "a source that did not open", gSeen.openFailed, 10);
    fuzz::RequireOccurred(ctx, "a tenth of a second at most was added", gSeen.elapsedCapped, 5);
}

namespace snd_ea_test {
uint32_t SourceThrow(Obj *, uint32_t *) { throw std::runtime_error("close"); }

// One of our sounds, held by the test, in a world where nothing fails.
struct OurSound {
    cGZSndEa *sound;
    OurSound()
    {
        NewWorld(3);
        gWorld.system = gWorld.renderer = true;
        gWorld.failRate = 0;
        gWorld.channels = 2;
        gOriginal = false;
        gRng.seed(3);
        for (unsigned i = 0; i < 2; ++i) {
            gWorld.format[i] = {1, 2, 22050, 0, 4, 16, 0};
            F(kSourceA + i).value[1] = 64;
        }
        sound = static_cast<cGZSndEa *>(cGZSndEa::Create());
        svcfx::AddRange(sound, kSize, kTag);
        sound->AddRef();
    }
    ~OurSound() { sound->Release(); }
    cIGZSnd &Snd() { return *sound; }
    cIGZUnknown *Source(unsigned i) { return reinterpret_cast<cIGZUnknown *>(&F(kSourceA + i)); }
};
} // namespace snd_ea_test

DIFF_TEST(SndEa_Deviations, 0xb1507e)
{
    Patches patches;
    const auto expect = [&](bool ok, const char *what) {
        ++ctx.cases;
        if (!ok) ctx.Fail("SndEa_Deviations: %s", what);
    };
    { // 0xb150fa: a source whose frames have no size does not load, and is closed
        for (const uint16_t channels : {uint16_t(0), uint16_t(1)}) {
            OurSound s;
            gWorld.format[0].mChannels = channels, gWorld.format[0].mBitsPerSample = channels ? 4 : 16;
            s.sound->SetDataSource(s.Source(0), 2);
            expect(!s.Snd().Play(0x400, 0, 0) && !s.Snd().IsLoaded() && !s.Snd().IsPlaying(), "a frame size of 0 plays");
        }
    }
    { // 0xb14f77: a half frame at the end is left out
        OurSound s;
        F(kSourceA).value[1] = 14;
        s.sound->SetDataSource(s.Source(0), 2);
        expect(s.Snd().Play(0x400, 0, 0) && gWorld.submitted.size() == 1, "14 bytes of 16-bit stereo do not play");
        const auto byte = [&](uint32_t i) { return uint8_t(i * 167u + F(kSourceA).id); };
        const uint8_t *const left = gWorld.submitted[0], *const right = left + 7; // the second half of the block
        bool same = true;
        for (uint32_t frame = 0; frame < 3; ++frame)
            for (uint32_t i = 0; i < 2; ++i) {
                same &= right[frame * 2 + i] == byte(frame * 4 + 2 + i);
                if (frame * 2 + i < 6) same &= left[frame * 2 + i] == byte(frame * 4 + i);
            }
        expect(same, "the channels of 14 bytes are not taken apart");
        expect(right[6] == byte(13), "something is written past the third frame");
        s.Snd().Stop();
    }
    { // 0xb14868: the source can be taken away
        OurSound s;
        s.sound->SetDataSource(s.Source(0), 2);
        expect(s.sound->SetDataSource(nullptr, 2) && !s.sound->GetDataSource() && F(kSourceA).refs == 1000, "a source stays");
        expect(!s.Snd().Load(), "a sound without a source loads");
    }
    { // 0xb142c5: a try without services leaves nothing behind, and a later one finds them
        OurSound s;
        s.sound->SetDataSource(s.Source(0), 2);
        gWorld.renderer = false;
        for (int i = 0; i < 2; ++i) expect(!s.Snd().Play(0x400, 0, 0), "a sound plays without a renderer");
        expect(!cGZSndEa::Services().users && !cGZSndEa::Services().system && F(kSystem).refs == 1000, "a failed try is counted");
        gWorld.renderer = true;
        expect(s.Snd().Play(0x400, 0, 0) && cGZSndEa::Services().users == 1, "a sound does not play once there are services");
        s.Snd().Stop();
    }
    { // 0xb14677: a looping sound without data leaves no player with the mixer
        OurSound s;
        F(kSourceA).value[1] = 0;
        s.sound->SetDataSource(s.Source(0), 2);
        expect(!s.Snd().Play(0x400, 1, 0) && gWorld.voiceMade && !gWorld.players, "a player is left");
    }
    { // 0xb16195 / 0xb163b0 / 0xb16740: the table and each node have their own reference on a filter
        OurSound s;
        s.sound->SetDataSource(s.Source(0), 2);
        s.Snd().Play(0x400, 0, 0);
        const auto filter = reinterpret_cast<cIGZUnknown *>(&gFilter[0]);
        expect(s.sound->AddFilter(filter, 7) && gFilter[0].refs == 1003 && gWorld.nodes.size() == 2, "a stereo sound's filter is not held three times");
        expect(s.sound->RemoveFilter(7) && gFilter[0].refs == 1000 && gWorld.nodes.empty(), "a removed filter is still held");
        s.Snd().Stop();
    }
    { // 0xb14541: a source that throws as it is closed after a failed load is let go. (The original's handler does the same;
      // the test's image can't run it.)
        OurSound s;
        F(kSourceA).value[1] = 0;
        F(kSourceA).Set(7, "", 0, &SourceThrow);
        s.sound->SetDataSource(s.Source(0), 2);
        expect(!s.Snd().Load() && !s.sound->GetDataSource() && F(kSourceA).refs == 1000, "a source that throws is kept");
    }
    { // The packet: its one interface, and data that is there already
        NewWorld(3);
        gWorld.failRate = 0;
        auto *const packet = new cGZSndEaPacket; // held by the QueryInterface
        void *out = nullptr;
        expect(packet->QueryInterface(1, &out) && out == packet && !packet->QueryInterface(2, &out), "a packet's interfaces");
        expect(packet->SetSize(100) && packet->SetSize(60) && packet->Size() == 60 && gWorld.mallocs == 1, "a smaller size takes memory");
        uint8_t *const before = packet->Data();
        expect(packet->SetSize(60) && packet->Data() == before && gWorld.mallocCalls == 1, "the same size takes new memory");
        expect(packet->SetSize(61) && packet->Size() == 61 && gWorld.mallocs == 1 && gWorld.mallocCalls == 2, "a larger size keeps the old memory");
        expect(packet->RightChannel() == packet->Data() + 30, "the right channel's place");
        packet->Release();
        expect(gWorld.mallocs == 0, "a packet leaves its memory");
    }
}
