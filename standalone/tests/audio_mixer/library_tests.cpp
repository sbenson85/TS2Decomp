// The library's own bookkeeping: its heap, node lists, voices, packet queues and tempo streams.
#include "harness.h"
#include "rig.h"

#include <cstdlib>
#include <string>

namespace golden {
namespace {

using namespace isnd;

// A heap of its own.
struct HeapBuffer {
    alignas(16) uint8_t bytes[2048];
    HeapBuffer() : bytes{} { InitializeHeap(bytes, int(sizeof bytes)); }
    int Offset(const void *block) const { return int(static_cast<const uint8_t *>(block) - MixerHeap()->base); }
};

void HeapReuse(Test &t)
{
    HeapBuffer heap;
    void *const a = HeapAllocate(1), *const b = HeapAllocate(32), *const c = HeapAllocate(17), *const d = HeapAllocate(16);
    t.Eq("first", heap.Offset(a), 0);
    t.Eq("rounded to 16", heap.Offset(b), 16);
    t.Eq("third", heap.Offset(c), 48);
    t.Eq("fourth", heap.Offset(d), 80);
    HeapFree(b);
    HeapFree(c);
    void *const big = HeapAllocate(64);
    t.Eq("two freed neighbours make one gap", heap.Offset(big), 16);
    t.Eq("no gap left", heap.Offset(HeapAllocate(8)), 96);
    HeapFree(a);
    t.Eq("front gap", heap.Offset(HeapAllocate(16)), 0);
    HeapFree(big);
    t.Eq("too large for the gap", heap.Offset(HeapAllocate(96)), 112);
}

void HeapFull(Test &t)
{
    HeapBuffer heap;
    std::vector<void *> blocks;
    while (void *const block = HeapAllocate(128)) blocks.push_back(block);
    t.Eq("blocks that fit", blocks.size(), 14);
    t.True("too large", HeapAllocate(1 << 20) == nullptr);
    const int before = MixerHeap()->last;
    uint8_t outside;
    HeapFree(&outside);
    t.Eq("a foreign pointer is ignored", MixerHeap()->last, before);
    Initialized() = true;
    const int used = HeapPercentUsed();
    for (void *const block : blocks) HeapFree(block);
    t.Eq("empty again", MixerHeap()->last, 0);
    t.Eq("the peak stays", HeapPercentUsed(), used);
    t.True("nearly full", used > 85 && used <= 100);
    Initialized() = false;
    t.Eq("not started", HeapPercentUsed(), kStatusNotStarted);
}

void HeapGrow(Test &t)
{
    HeapBuffer heap;
    void *block = nullptr;
    int capacity = 0;
    GrowArray(&block, &capacity, 5, 4);
    t.Eq("first as wanted", capacity, 5);
    for (int i = 0; i < 5; ++i) static_cast<int *>(block)[i] = i * i;
    GrowArray(&block, &capacity, 11, 4);
    t.Eq("doubled twice", capacity, 20);
    for (int i = 0; i < 5; ++i) t.Eq("kept", static_cast<int *>(block)[i], i * i);
    GrowArray(&block, &capacity, 3, 4);
    t.Eq("never shrinks", capacity, 20);
    t.Eq("one block", MixerHeap()->last, -1);
}

std::string Orders(MixNode *node)
{
    std::string text;
    for (; node; node = node->next) text += std::to_string(node->order) + ' ';
    return text;
}

void NodeLists(Test &t)
{
    MixNode nodes[4]{};
    const uint16_t orders[4] = {kDecoderOrder, kOutputOrder, kResamplerOrder, kResamplerOrder};
    MixNode *list = nullptr;
    for (int i = 0; i < 4; ++i) {
        nodes[i].order = orders[i];
        InsertNode(&list, &nodes[i]);
    }
    t.True("lowest first", Orders(list) == "0 160 160 240 ");
    t.True("equal order goes in front", nodes[1].next == &nodes[3]);
    t.True("back link", nodes[0].previous == &nodes[2]);
    RemoveNode(&list, &nodes[2]);
    t.True("middle gone", Orders(list) == "0 160 240 " && nodes[0].previous == &nodes[3]);
    RemoveNode(&list, &nodes[2]);
    t.True("absent ignored", Orders(list) == "0 160 240 ");
    RemoveNode(&list, &nodes[1]);
    t.True("head gone", list == &nodes[3]);
}

void VoiceAllocation(Test &t)
{
    Rig rig;
    int id = 0;
    t.Eq("first", AllocateChannels(1, 10, &id, 0, 8), 0);
    t.Eq("id", id, 0x100);
    t.Eq("pair", AllocateChannels(2, 10, &id, 0, 8), 1);
    t.Eq("its id", id, 0x201);
    t.Eq("second channel", Voices()[1].channels[1], 2);
    t.Eq("has no id", Voices()[2].id, -1);
    t.Eq("leader", LeadingVoice(2), 1);
    t.Eq("channel number", ChannelNumber(2), 1);
    t.Eq("found", FindVoice(0x201), 1);
    t.Eq("stale id", FindVoice(0x101), kErrorVoiceNotFound);
    t.Eq("out of range", FindVoice(0x2ff), kErrorVoiceNotFound);
    t.Eq("negative", FindVoice(-1), kErrorVoiceNotFound);
}

// Fills every voice with a sound of the priority, each younger than the one before.
void Fill(int priority)
{
    int id;
    for (int i = 0; i < Rig::kVoices; ++i) {
        ++ServiceTick();
        AllocateChannels(1, priority, &id, 0, 8);
        VoicePlayers()[i].stop = [](VoiceChannels *) {};
    }
}

void VoiceStealing(Test &t)
{
    Rig rig;
    int id;
    Fill(20);
    t.Eq("lower priority finds none", AllocateChannels(1, 19, &id, 0, 8), kErrorNoVoice);
    Voices()[5].priority = 10;
    t.Eq("least important goes", AllocateChannels(1, 19, &id, 0, 8), 5);
    Voices()[5].priority = 20;
    t.Eq("equal: the oldest", AllocateChannels(1, 20, &id, 0, 8), 0);
    CurrentSettings().options.stealEqualPriority = 0;
    t.Eq("equal not taken", AllocateChannels(1, 19, &id, 0, 8), kErrorNoVoice);
    for (int i = 0; i < 8; ++i) Voices()[i].priority = 101;
    t.Eq("protected", AllocateChannels(1, 255, &id, 0, 8), kErrorNoVoice);
}

void VoiceGroups(Test &t)
{
    Rig rig;
    int id;
    for (int i = 0; i < 3; ++i) AllocateChannels(1, 10, &id, 0, 8);
    for (int i = 0; i < 3; ++i) Voices()[i].group = 4;
    Voices()[0].groupLeader = 1;
    int cursor = -1, members = 0;
    while (NextInGroup(1, &cursor)) ++members;
    t.Eq("members", members, 3);
    VoiceFinished(0);
    t.Eq("the group's leader waits", Voices()[0].state, kVoiceWaiting);
    VoiceFinished(1);
    t.Eq("one gone", Voices()[1].state, kVoiceFree);
    VoiceFinished(2);
    t.Eq("last", Voices()[2].state, kVoiceFree);
    t.Eq("and the leader with it", Voices()[0].state, kVoiceFree);
    cursor = -1;
    t.Eq("alone", NextInGroup(0, &cursor), 1);
    t.Eq("only once", NextInGroup(0, &cursor), 0);
}

void Codecs(Test &t)
{
    Rig rig;
    Options &options = CurrentSettings().options;
    options.codecCount = 3;
    options.codecs[0] = 0x24;
    options.codecs[1] = 0x44;
    options.codecs[2] = 0x28;
    SampleFormat any{};
    int index = 0;
    t.Eq("any takes the first", NextCodec(&index, &any), 0x24);
    t.Eq("then the second", NextCodec(&index, &any), 0x44);
    SampleFormat wanted{};
    wanted.codecBits = 0x08;
    index = 0;
    t.Eq("by encoding", NextCodec(&index, &wanted), 0x28);
    t.Eq("no more", NextCodec(&index, &wanted), 0);
}

// ---- packet players ----

struct Events {
    std::vector<const uint8_t *> released;
    int played = 0, calls = 0;
};
void __cdecl Released(const uint8_t *samples, void *context) { static_cast<Events *>(context)->released.push_back(samples); }
void __cdecl Played(int, int frames, void *context)
{
    static_cast<Events *>(context)->played += frames;
    ++static_cast<Events *>(context)->calls;
}

struct Player {
    Events events;
    std::vector<uint8_t> memory;
    int number;

    explicit Player(int slots)
        : memory(PacketPlayerSize(slots)),
          number(CreatePacketPlayer(&Released, &Played, &events, memory.data(), uint32_t(memory.size())))
    {
    }
    PacketPlayer &State() { return *PacketPlayers()[number]; }
};

Packet MakePacket(const void *samples, int frames, const void *second = nullptr)
{
    Packet packet{};
    packet.frames = frames;
    packet.samples[0] = static_cast<const uint8_t *>(samples);
    packet.samples[1] = static_cast<const uint8_t *>(second);
    return packet;
}

void PacketQueue(Test &t)
{
    Rig rig;
    t.Eq("size", PacketPlayerSize(5), sizeof(PacketPlayer) + 5 * sizeof(PacketPlayer::Slot));
    Player player(4), other(2);
    t.Eq("first number", player.number, 0);
    t.Eq("second number", other.number, 1);
    t.Eq("capacity", player.State().capacity, 4);
    player.State().format = {44100, 1, kCodecSigned16};
    const Packet packet = MakePacket("x", 100);
    t.Eq("first", SubmitPacket(0, &packet), 0);
    t.Eq("second", SubmitPacket(0, &packet), 1);
    t.Eq("third", SubmitPacket(0, &packet), 2);
    t.Eq("full", SubmitPacket(0, &packet), kStatusQueueFull);
    t.Eq("frames", QueuedFrames(0), 300);
    Player third(2), fourth(2);
    std::vector<uint8_t> memory(512);
    t.Eq("no more players", CreatePacketPlayer(nullptr, nullptr, nullptr, memory.data(), 512), kErrorNoVoice);
    t.Eq("release", ReleasePacketPlayer(1), 0);
    t.Eq("its number is free", CreatePacketPlayer(nullptr, nullptr, nullptr, memory.data(), 512), 1);
    Initialized() = false;
    t.Eq("not started", QueuedFrames(0), kStatusNotStarted);
    t.Eq("nor submit", SubmitPacket(0, &packet), kStatusNotStarted);
}

void PacketTaking(Test &t)
{
    Rig rig;
    Player player(4);
    PacketPlayer &state = player.State();
    state.format = {44100, 2, kCodecSigned16};
    state.clockChannel = 1;
    static const uint8_t samples[4] = {};
    const Packet first = MakePacket(samples, 100, samples + 1), second = MakePacket(samples + 2, 50);
    SubmitPacket(0, &first);
    SubmitPacket(0, &second);
    int frames = 0, continues = 9;
    t.True("left", TakePacket(0, 0, &frames, &continues) == samples);
    t.Eq("frames", frames, 100);
    t.Eq("fresh", continues, 0);
    t.Eq("still queued as frames", QueuedFrames(0), 150);
    t.Eq("not started for one channel", state.startedFrames, 0);
    DeliverPacketEvents();
    t.Eq("not released before every channel has it", player.events.released.size(), 0);
    t.True("right", TakePacket(0, 1, &frames, &continues) == samples + 1);
    t.Eq("counted as started", state.startedFrames, 100);
    t.True("left goes on", TakePacket(0, 0, &frames, &continues) == samples + 2);
    DeliverPacketEvents();
    t.Eq("released when a channel comes back", player.events.released.size(), 1);
    t.True("nothing for this channel", TakePacket(0, 1, &frames, &continues) != nullptr);
    t.True("end of the queue", TakePacket(0, 0, &frames, &continues) == nullptr);
    PacketFramesPlayed(0, 0, 40); // not the clock
    PacketFramesPlayed(0, 1, 60);
    DeliverPacketEvents();
    t.Eq("then the second", player.events.released.size(), 2);
    t.True("the first packet's", !player.events.released.empty() && player.events.released[0] == samples);
    t.Eq("played", player.events.played, 60);
    t.Eq("one call", player.events.calls, 1);
    t.Eq("left to play", QueuedFrames(0), 90);
}

void PacketDefaults(Test &t)
{
    PacketSound sound;
    std::fill_n(reinterpret_cast<uint8_t *>(&sound), sizeof sound, uint8_t(0xcc));
    PacketControls controls{};
    DefaultPacketSound(&sound);
    DefaultPacketControls(&controls);
    t.Eq("volume", sound.volume, 127);
    t.Eq("revision", sound.codecRevision, 0);
    t.True("no stream header", sound.streamHeaders[5] == nullptr);
    t.Eq("bend", controls.bend, 64);
    t.Eq("pitch", controls.pitch, 0x1000);
    t.Eq("tempo", controls.tempo, 0x1000);
    t.Eq("lowpass", controls.lowpass, 0xffff);
    t.Eq("dry", controls.dryLevel, 127);
    t.Eq("send", controls.sendLevel, 0);
}

// Plays two packets through the mixer and returns the left output.
std::vector<int16_t> PlayTwo(Test &t, int codec, int revision, const std::vector<uint8_t> &first,
                             const std::vector<uint8_t> &second, int frames)
{
    Player player(4);
    const PacketFormat format = {Rig::kRate, 1, uint8_t(codec)};
    PacketSound sound{};
    PacketControls controls{};
    DefaultPacketSound(&sound);
    DefaultPacketControls(&controls);
    sound.codecRevision = uint8_t(revision);
    const int id = PlayPackets(player.number, &format, &sound, &controls);
    t.True("playing", id >= 0 && IsVoiceOver(id) == 0);
    for (const auto *data : {&first, &second}) {
        const Packet packet = MakePacket(data->data(), frames);
        SubmitPacket(player.number, &packet);
    }
    std::vector<int16_t> left;
    for (int block = 0; block < 4; ++block) {
        const std::vector<int16_t> out = Rig::Mix(256);
        for (size_t i = 0; i < out.size(); i += 2) left.push_back(out[i]);
        DeliverPacketEvents();
    }
    t.Eq("all reported", player.events.played, 2 * frames);
    t.Eq("nothing queued", QueuedFrames(player.number), 0);
    t.True("first released", !player.events.released.empty() && player.events.released[0] == first.data());
    StopPackets(player.number);
    t.Eq("stopped", IsVoiceOver(id), 1);
    ReleasePacketPlayer(player.number);
    return left;
}

void PacketPcm(Test &t)
{
    Rig rig;
    std::vector<uint8_t> first(200), second(200);
    for (int i = 0; i < 100; ++i) {
        reinterpret_cast<int16_t *>(first.data())[i] = 1000;
        reinterpret_cast<int16_t *>(second.data())[i] = -2000;
    }
    const std::vector<int16_t> left = PlayTwo(t, kCodecSigned16, 0, first, second, 100);
    t.Eq("first packet", left[50], 706); // 1000 * 180 / 255
    t.Eq("second follows at once", left[150], -1412);
    t.Eq("then silence", std::count(left.begin() + 200, left.end(), int16_t(0)), 824);
}

void PacketXa(Test &t)
{
    Rig rig;
    const std::vector<uint8_t> noise = Noise(61, 30);
    std::vector<uint8_t> first = {0x05}, second = {0x15};
    first.insert(first.end(), noise.begin(), noise.begin() + 14);
    second.insert(second.end(), noise.begin() + 14, noise.begin() + 28);
    t.Eq("revision 2 digest", Digest(PlayTwo(t, kCodecXa, 2, first, second, 28)), 0x9fce37db8e2067adull);
    // Before revision 2 the two samples to go on from come first.
    const uint8_t history[4] = {0x00, 0x10, 0x00, 0x20};
    first.insert(first.begin(), history, history + 4);
    second.insert(second.begin(), history, history + 4);
    t.Eq("revision 1 digest", Digest(PlayTwo(t, kCodecXa, 1, first, second, 28)), 0x88aef3255ad438e2ull);
}

void PacketMicroTalk(Test &t)
{
    Rig rig;
    const std::vector<uint8_t> first = Noise(71, 1024), second = Noise(72, 1024);
    t.Eq("digest", Digest(PlayTwo(t, kCodecMicroTalk10, 0, first, second, 300)), 0x151aa0823fa15682ull);
}

// ---- playing at another tempo ----

// The stream's header: a block of 2 * half frames, the length, and the same hint for every step.
std::vector<uint8_t> StreamHeader(int half, int frames, int hint = 0)
{
    std::vector<uint8_t> header(512, uint8_t(hint));
    header[0] = 0;
    header[1] = uint8_t(half);
    WriteBigEndian(header.data() + 2, uint32_t(frames), 4);
    return header;
}

struct Ramp16 : MixNode {
    int next = 0;
    int asked = 0;
    Ramp16() : MixNode{}
    {
        process = [](MixNode *node, int frames, float *, float *out, int) {
            Ramp16 &self = *static_cast<Ramp16 *>(node);
            self.asked = frames;
            for (int i = 0; i < frames; ++i) out[i] = float(self.next++);
            return frames;
        };
    }
};

void CrossFades(Test &t)
{
    float from[8], to[8], out[8];
    for (int i = 0; i < 8; ++i) from[i] = 0.0f, to[i] = 80.0f;
    from[4] = 8.0f;
    CrossFade(-3, from, to, out, 8);
    t.True("starts on the early samples", out[0] == 0.0f);
    t.True("ends near the late ones", out[7] > 60.0f);
    t.Eq("digest", Digest(out, sizeof out), 0x7fd01f7120e14ec2ull);
    CrossFade(3, from, to, out, 8);
    t.Eq("positive digest", Digest(out, sizeof out), 0x77a501a4126d5af2ull);
}

void TempoUnchanged(Test &t)
{
    StreamNode node{};
    const std::vector<uint8_t> header = StreamHeader(20, 1000);
    InitializeStream(&node, header.data(), -1);
    t.Eq("block", node.blockFrames, 40);
    t.Eq("length", node.framesLeft, 1000);
    std::vector<float> in(1100), out(1100);
    for (int i = 0; i < 1100; ++i) in[i] = float(i);
    t.Eq("input needed", InputNeeded(&node, 100), 120);
    t.Eq("made", Stretch(&node, 100, in.data(), out.data()), 100);
    for (int i = 0; i < 100; i += 7) t.Eq("as it was", int(out[i]), i);
    t.Eq("ready for later", node.readyFrames, 20);
    t.Eq("none needed for those", InputNeeded(&node, 20), 0);
}

// Stretches a whole sound of 1000 frames and returns it.
std::vector<float> Stretched(Test &t, int tempo, int expected)
{
    StreamNode node{};
    // A repeat or a skip is half a block and the hint: a whole block here, enough for half or twice the length.
    const std::vector<uint8_t> header = StreamHeader(20, 1000, 20);
    InitializeStream(&node, header.data(), -1);
    SetStreamTempo(&node, tempo);
    std::vector<float> in(4096), out(4096), all;
    for (int i = 0; i < 4096; ++i) in[i] = float(i % 97);
    int used = 0, made = 0;
    do {
        const int needed = InputNeeded(&node, 64);
        made = Stretch(&node, 64, in.data() + used, out.data());
        used += needed;
        all.insert(all.end(), out.begin(), out.begin() + made);
    } while (made == 64 && used <= 1000);
    t.True("about the wanted length", std::abs(int(all.size()) - expected) <= 80);
    t.Eq("the source was read to its end", used, 1000);
    return all;
}

void TempoSlower(Test &t)
{
    t.Eq("twice as long", Digest(Stretched(t, 0x2000, 2000)), 0xb2cc5fc24048c18full);
    t.Eq("half as long again", Digest(Stretched(t, 0x1800, 1500)), 0x89b7ca3f5a2cbec0ull);
}

void TempoFaster(Test &t)
{
    t.Eq("half", Digest(Stretched(t, 0x800, 500)), 0x796a4c39c23e949bull);
    t.Eq("three quarters", Digest(Stretched(t, 0xc00, 750)), 0x9ab0cf59ca4d020bull);
}

// 63 samples needed: with the 8 bytes kept free in front they don't fit 64.
void StreamBufferBoundary(Test &t)
{
    Rig rig;
    Ramp16 source;
    StreamNode node{};
    const std::vector<uint8_t> header = StreamHeader(50, 63);
    InitializeStream(&node, header.data(), -1);
    node.next = &source;
    node.bufferBytes = 0;
    std::vector<float> scratch(512), out(512);
    t.Eq("made", node.process(&node, 100, scratch.data(), out.data(), 0), 100);
    t.Eq("asked", source.asked, 63);
    t.Eq("room for the spare samples", node.bufferCapacity, 128);
    for (int i = 0; i < 63; i += 9) t.Eq("sample", int(out[i]), i);
    t.Eq("last", int(out[62]), 62);
    t.Eq("silence after the end", std::count(out.begin() + 63, out.begin() + 100, 0.0f), 37);
    node.process(&node, 100, scratch.data(), out.data(), 0);
    t.Eq("once over, the source is asked for no more than a little", source.asked, 200);
    node.destroy(&node);
    t.True("freed", node.buffer == nullptr && node.bufferCapacity == 0);
}

void StreamWaitsForPackets(Test &t)
{
    Rig rig;
    Player player(4);
    player.State().format = {44100, 1, kCodecXa};
    Ramp16 source;
    StreamNode node{};
    const std::vector<uint8_t> header = StreamHeader(20, 1000);
    InitializeStream(&node, header.data(), -1);
    node.packetPlayer = player.number;
    node.next = &source;
    std::vector<float> scratch(2048), out(2048);
    t.Eq("waits", node.process(&node, 100, scratch.data(), out.data(), 0), 0);
    t.Eq("asked nothing", source.asked, 0);
    const Packet packet = MakePacket("x", 200);
    SubmitPacket(player.number, &packet);
    t.Eq("goes on", node.process(&node, 100, scratch.data(), out.data(), 0), 100);
}

} // namespace

std::vector<Case> LibraryCases()
{
    return {
        {"heap reuses and coalesces gaps", &HeapReuse},
        {"heap full", &HeapFull},
        {"heap arrays grow", &HeapGrow},
        {"node lists", &NodeLists},
        {"voice allocation and ids", &VoiceAllocation},
        {"voice stealing by priority", &VoiceStealing},
        {"voice groups", &VoiceGroups},
        {"codec choice", &Codecs},
        {"packet queue", &PacketQueue},
        {"packet taking and events", &PacketTaking},
        {"packet defaults", &PacketDefaults},
        {"pcm packets through the mixer", &PacketPcm},
        {"xa packets through the mixer", &PacketXa},
        {"microtalk packets through the mixer", &PacketMicroTalk},
        {"cross fades", &CrossFades},
        {"tempo unchanged", &TempoUnchanged},
        {"tempo slower", &TempoSlower},
        {"tempo faster", &TempoFaster},
        {"stream buffer boundary (needed % 64 == 63)", &StreamBufferBoundary},
        {"stream waits for packets", &StreamWaitsForPackets},
    };
}

} // namespace golden
