// Differential tests for the decoders of EA's iSND mixer. audio_ea_mixer_fixture.h has the comparison and
// audio_ea_mixer_samples.h makes the sounds.
//
// Narrowings (what no encoder writes and no caller asks for):
// - 0xf0edb, 0xf0fd0: predictors 0 to 3 only: 0xf0f3c and 0xf1032 read what follows the table beyond.
// - 0xf07cf: a lag of up to 216 in a frame's first subframe: 0xf098a reads the
//   decoder's fields before the history beyond.
// - 0xf0b74: raw samples that lie inside the frame: 0xf0ca1 writes them wherever the stream says.
// - 0xef1ef: no raw blocks in a loop of revision 1 or before: 0xef297 finds the loop's block by its number.
// - 0xef4d6: a packet has samples for every channel: 0xef508 reads from the -1 that stands for none.
#include "audio_ea_mixer_samples.h"

namespace ea_mixer_test {

namespace {

constexpr int kSoundBytes = kSampleBytes / 2; // room for one sound; a loop's is in the other half
constexpr int kPacketBytes = kSampleBytes / 16;

} // namespace

// ---- XA ----

DIFF_TEST(EaMixer_XaDecoder, 0xf0d21)
{
    Session s(ctx);
    s.label = "XA";
    uint64_t refused = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        if (!s.Reset(seed)) break;
        SetUpDecoding(s, 1);
        XaDecoder *const decoder = Node<XaDecoder>(0);
        s.Compare(
            0xf10c5, [&] { return Address(ctx.Original<void *(__thiscall *)(void *)>(0xf10c5)(decoder)); },
            [&] { return Address(new (decoder) XaDecoder); });

        WriteXa(s, gArena.samples, 40 * kXaBlockFrames, true);
        XaDecoder::State &state = *Node<XaDecoder::State>(1);
        state = {int(s.Draw(6 * kXaBlockFrames)), {s.Unit() * 9000.0f, s.Unit() * -9000.0f}, gArena.samples, Samples(0)};
        s.Check(0xf0fd0, &DecodeXaBlocks, &state);
        state = {int(s.Draw(6 * kXaBlockFrames)), {s.Unit() * 9000.0f, s.Unit() * -9000.0f}, gArena.samples, Samples(0)};
        s.Check(0xf0edb, &DecodeXaBlocksSse, &state);
        state.in = gArena.samples;
        s.Check(0xf0e5d, &DecodeRawXaBlock, &state);
        gArena.samples[0] = kRawMarker;
        state.in = gArena.samples;
        s.Check(0xf0e5d, &DecodeRawXaBlock, &state);

        WriteXa(s, gArena.samples, 40 * kXaBlockFrames, true);
        int left = 0;
        for (int round = 0; round < 14; ++round) {
            const int frames = int(1 + s.Draw(20 * kXaBlockFrames));
            const uint8_t *const data = s.Draw(8) ? gArena.samples : nullptr;
            if (s.Check(0xf0cf5, &XaDecoder::Start, decoder, data, s.rng(), frames) == 0)
                left = frames;
            else
                ++refused;
            const int wanted = int(s.Draw(4) ? 1 + s.Draw(300) : s.Draw(20));
            left -= s.Compare(
                0xf0d21,
                [&] {
                    float *out = Samples(1);
                    return ctx.Original<int(__thiscall *)(void *, float **, int)>(0xf0d21)(decoder, &out, wanted);
                },
                [&] {
                    float *out = Samples(1);
                    const int made = decoder->Decode(&out, wanted);
                    if (out != Samples(1) + made) s.ctx.Fail("XA: Decode moved its output by %d", int(out - Samples(1)));
                    return made;
                });
            using History = XaDecoder::History;
            History *const history = s.Out<History>();
            s.Compare(
                0xf0e1c, [&] { ctx.Original<void(__thiscall *)(void *, History *)>(0xf0e1c)(decoder, history); },
                [&] { *history = decoder->GetHistory(); });
            if (s.Draw(4)) continue;
            *history = {s.Unit() * 20000.0f, s.Unit() * -20000.0f};
            s.Check(0xf0e45, &XaDecoder::SetHistory, decoder, history);
        }
    }
    fuzz::RequireOccurred(ctx, "the decoder was still busy, or got no data", refused, 100);
}

// ---- MicroTalk ----

DIFF_TEST(EaMixer_MicroTalkParts, 0xf0030)
{
    Session s(ctx);
    s.label = "MicroTalk parts";
    for (const uint32_t seed : fuzz::Seeds(300)) {
        if (!s.Reset(seed)) break;
        SetUpDecoding(s, 1);
        MicroTalkStream::BitReader *const reader = Node<MicroTalkStream::BitReader>(0);
        *reader = {gArena.samples, s.rng() & 0xffff, 16};
        for (int i = 0; i < 12; ++i) {
            const int bits = int(1 + s.Draw(8));
            s.Compare(
                0xefe0f,
                [&] {
                    return ctx.Original<uint32_t(__fastcall *)(int, MicroTalkStream::BitReader *)>(0xefe0f)(bits, reader);
                },
                [&] { return reader->Read(bits); });
            s.Compare(
                0xefe47,
                [&] { ctx.Original<void(__cdecl *)(MicroTalkStream::BitReader *, int)>(0xefe47)(reader, bits); },
                [&] { reader->Skip(bits); });
        }
        for (int i = 0; i < 4; ++i) {
            const int multipulse = int(s.Draw(4) != 0), stride = int(1 + s.Draw(2));
            s.Compare(
                0xefe7a,
                [&] {
                    ctx.Original<void(__cdecl *)(void *, int, float *, int)>(0xefe7a)(reader, multipulse, Samples(0), stride);
                },
                [&] { ReadExcitation(reader, multipulse != 0, Samples(0), stride); });
        }

        float *const reflection = Samples(1), *const prediction = Samples(2);
        for (int i = 0; i < MicroTalkStream::kOrder; ++i) reflection[i] = s.Unit() * 1.99f - 0.995f;
        s.Compare(
            0xeffa4,
            [&] {
                Call(RegisterCall{.esi = Word(reflection), .count = 1, .stack = {Word(prediction)},
                    .function = GameAddress<void>(0xeffa4)});
            },
            [&] { ReflectionToPrediction(reflection, prediction); });

        MicroTalkStream *const decoder = Node<MicroTalkStream>(1);
        s.Compare(
            0xf0a7c, [&] { return Address(ctx.Original<void *(__thiscall *)(void *)>(0xf0a7c)(decoder)); },
            [&] { return Address(new (decoder) MicroTalkStream); });
        MicroTalkWriter(s).Write(gArena.samples, 1000, false, false);
        const auto readHeader = [&](const uint8_t *data, int readsSettings) {
            s.Compare(
                0xf0708,
                [&] { ctx.Original<void(__stdcall *)(const uint8_t *, void *, int)>(0xf0708)(data, decoder, readsSettings); },
                [&] { decoder->ReadHeader(data, readsSettings); });
        };
        readHeader(gArena.samples, 1);
        s.Compare(
            0xf07cf, [&] { ctx.Original<void(__cdecl *)(void *)>(0xf07cf)(decoder); }, [&] { decoder->DecodeFrame(); });
        const int block = int(s.Draw(36)), blocks = int(s.Draw(uint32_t(37 - block)));
        s.Compare(
            0xf0030,
            [&] {
                Call(RegisterCall{.eax = Word(block * MicroTalkStream::kOrder), .edi = Word(decoder), .count = 1,
                    .stack = {Word(blocks)}, .function = GameAddress<void>(0xf0030)});
            },
            [&] { decoder->Synthesize(block * MicroTalkStream::kOrder, blocks); });
        readHeader(gArena.samples + 30, 0);
    }
}

DIFF_TEST(EaMixer_MicroTalkDecoder, 0xf0b74)
{
    Session s(ctx);
    s.label = "MicroTalk";
    uint64_t refused = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        if (!s.Reset(seed)) break;
        SetUpDecoding(s, 1);
        MicroTalkStream *const decoder = new (Node<MicroTalkStream>(0)) MicroTalkStream;
        MicroTalkWriter writer(s);
        const int hasRaw = int(s.Draw(2));
        s.Check(0xf0b67, &MicroTalkStream::SetHasRawSamples, decoder, hasRaw);
        int left = 0;
        for (int round = 0; round < 14; ++round) {
            using Carry = MicroTalkStream::Carry;
            Carry *const carry = s.Out<Carry>();
            s.Compare(
                0xf0b18, [&] { ctx.Original<void(__thiscall *)(void *, Carry *)>(0xf0b18)(decoder, carry); },
                [&] { *carry = decoder->GetCarry(); });
            if (left == 0) {
                const bool continues = round > 0 && s.Draw(2);
                carry->readsHeader = !continues;
                s.Compare(
                    0xf0b49,
                    [&] { ctx.Original<void(__thiscall *)(void *, const Carry *, int)>(0xf0b49)(decoder, carry, 0); },
                    [&] { decoder->SetCarry(carry); });
                if (s.Draw(8) == 0) refused += s.Check(0xf0ab7, &MicroTalkStream::Start, decoder, nullptr, 1, 1) < 0;
                left = int(1 + s.Draw(1500));
                writer.Write(gArena.samples, left, hasRaw != 0, continues);
                s.Check(0xf0ab7, &MicroTalkStream::Start, decoder, gArena.samples, s.rng(), left);
            } else if (s.Draw(4) == 0) {
                refused += s.Check(0xf0ab7, &MicroTalkStream::Start, decoder, gArena.samples, 1, 1) < 0;
            }
            const int wanted = int(1 + s.Draw(900));
            left -= s.Compare(
                0xf0b74,
                [&] {
                    float *out = Samples(1);
                    return ctx.Original<int(__thiscall *)(void *, float **, int)>(0xf0b74)(decoder, &out, wanted);
                },
                [&] {
                    float *out = Samples(1);
                    const int made = decoder->Decode(&out, wanted);
                    if (out != Samples(1) + made) s.ctx.Fail("MicroTalk: Decode moved its output by %d", int(out - Samples(1)));
                    return made;
                });
        }
    }
    fuzz::RequireOccurred(ctx, "the decoder was still busy, or got no data", refused, 100);
}

// ---- the nodes ----

namespace {

struct DecoderFunctions {
    uint32_t initializeAt;
    DecoderInit initialize;
    uint32_t processAt;
    NodeProcess process;
    uint32_t destroyAt;
    NodeDestroy destroy;
};

constexpr DecoderFunctions kOnce[] = {
    {0xef708, &InitializePcmOnce, 0xef67c, &ProcessPcmOnce, 0, nullptr},
    {0xef476, &InitializeXaOnce, 0xef417, &ProcessXaOnce, 0xeecc9, &FreeDecoder<XaOnceNode>},
    {0xeefd5, &InitializeMicroTalkOnce, 0xeef72, &ProcessMicroTalkOnce, 0xeefc2, &FreeDecoder<MicroTalkOnceNode>},
};
constexpr DecoderFunctions kLoop[] = {
    {0xef64b, &InitializePcmLoop, 0xef5e0, &ProcessPcmLoop, 0, nullptr},
    {0xef384, &InitializeXaLoop, 0xef1ef, &ProcessXaLoop, 0xeecc9, &FreeDecoder<XaLoopNode>},
    {0xeecdc, &InitializeMicroTalkLoop, 0xeec47, &ProcessMicroTalkLoop, 0xeecc9, &FreeDecoder<MicroTalkLoopNode>},
};
constexpr DecoderFunctions kPackets[] = {
    {0xef599, &InitializePcmPackets, 0xef4d6, &ProcessPcmPackets, 0, nullptr},
    {0xef182, &InitializeXaPackets, 0xef078, &ProcessXaPackets, 0xeecc9, &FreeDecoder<XaPacketsNode>},
    {0xeef04, &InitializeMicroTalkPackets, 0xeed74, &ProcessMicroTalkPackets, 0xeeef1,
     &FreeDecoder<MicroTalkPacketsNode>},
};
constexpr uint8_t kCodecs[] = {kCodecSigned16, kCodecXa, kCodecMicroTalk10};

void RandomParams(Session &s, DecoderParams &params, int encoding)
{
    params.samples = gArena.samples;
    params.loopSamples = gArena.samples + kSoundBytes;
    params.is16Bit = int(encoding == 0 && s.Draw(2));
    params.codecRevision = int(s.Draw(4));
    params.channel = 0;
}

int Process(Session &s, const DecoderFunctions &functions, MixNode *node)
{
    const int frames = int(s.Draw(3) ? 256 : 1 + s.Draw(700));
    return s.Check(functions.processAt, functions.process, node, frames, Samples(0), Samples(1), int(s.Draw(3)));
}

// The node's position is what the mixer is told through the parameters.
void CheckPosition(Session &s, const DecoderParams &params, const MixNode *node, int encoding, int expectedAt)
{
    const DecoderPosition ours = encoding == 0   ? &PositionOf<PcmOnceNode>
                                 : encoding == 2 ? &PositionOf<MicroTalkOnceNode>
                                 : expectedAt == 0xef46e ? &PositionOf<XaOnceNode>
                                                         : &PositionOf<XaLoopNode>;
    if (Address(params.getPosition) != Address(GameAddress<void>(uint32_t(expectedAt))))
        s.ctx.Fail("decoders seed %u: encoding %d gives another position function", s.seed, encoding);
    const int original = params.getPosition(node);
    if (encoding != 2 && original != ours(node)) s.ctx.Fail("decoders seed %u: the position is %d", s.seed, original);
}

void Destroy(Session &s, const DecoderFunctions &functions, MixNode *node)
{
    if (functions.destroy) s.Check(functions.destroyAt, functions.destroy, node);
}

} // namespace

DIFF_TEST(EaMixer_DecodeOnce, 0xef417)
{
    Session s(ctx, kHeapBytes);
    s.label = "once";
    uint64_t ended = 0;
    for (const uint32_t seed : fuzz::Seeds(240)) {
        if (!s.Reset(seed)) break;
        SetUpHeap(s);
        SetUpDecoding(s, 1);
        const int encoding = int(seed % 3);
        MixNode *const node = Node<MixNode>(0);
        DecoderParams &params = *Node<DecoderParams>(6);
        RandomParams(s, params, encoding);
        params.frameCount = 1 + s.Draw(3000);
        MicroTalkWriter speech(s);
        WriteSound(s, speech, kCodecs[encoding], params.codecRevision, gArena.samples, int(params.frameCount), false);
        const DecoderFunctions &functions = kOnce[encoding];
        s.Check(functions.initializeAt, functions.initialize, node, &params);
        for (int round = 0; round < 14; ++round) {
            const int made = Process(s, functions, node);
            CheckPosition(s, params, node, encoding, encoding == 1 ? 0xef46e : 0xeec3f);
            if (made < 0) {
                ++ended;
                break;
            }
        }
        Destroy(s, functions, node);
    }
    fuzz::RequireOccurred(ctx, "a sound ended", ended, 150);
}

DIFF_TEST(EaMixer_DecodeLoop, 0xef1ef)
{
    Session s(ctx, kHeapBytes);
    s.label = "loop";
    for (const uint32_t seed : fuzz::Seeds(300)) {
        if (!s.Reset(seed)) break;
        SetUpHeap(s);
        SetUpDecoding(s, 1);
        const int encoding = int(seed % 3);
        MixNode *const node = Node<MixNode>(0);
        DecoderParams &params = *Node<DecoderParams>(6);
        RandomParams(s, params, encoding);
        params.loopStart = int(s.Draw(6) ? s.Draw(1200) : s.Draw(30));
        params.loopEnd = params.loopStart + int(s.Draw(4) ? s.Draw(1200) : s.Draw(40));
        params.frameCount = uint32_t(params.loopEnd) + 1;
        MicroTalkWriter speech(s);
        const int revision = encoding == 2 ? 2 : params.codecRevision; // looped speech always has the raw markers
        WriteSound(s, speech, kCodecs[encoding], revision, gArena.samples, int(params.frameCount), false);
        WriteSound(s, speech, kCodecs[encoding], revision, gArena.samples + kSoundBytes,
                   params.loopEnd - params.loopStart + 1, false);
        const DecoderFunctions &functions = kLoop[encoding];
        s.Check(functions.initializeAt, functions.initialize, node, &params);
        for (int round = 0; round < 12; ++round) {
            Process(s, functions, node);
            CheckPosition(s, params, node, encoding, 0xeec3f);
        }
        Destroy(s, functions, node);
    }
}

DIFF_TEST(EaMixer_DecodePackets, 0xef078)
{
    Session s(ctx, kHeapBytes);
    s.label = "packets";
    uint64_t silent = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        if (!s.Reset(seed)) break;
        SetUpHeap(s);
        const int channels = int(1 + s.Draw(2));
        PacketPlayer &player = SetUpDecoding(s, channels);
        const int encoding = int(seed % 3);
        DecoderParams &params = *Node<DecoderParams>(6);
        RandomParams(s, params, encoding);
        const DecoderFunctions &functions = kPackets[encoding];
        for (int i = 0; i < channels; ++i) {
            params.channel = i;
            s.Check(functions.initializeAt, functions.initialize, Node<MixNode>(i), &params);
        }

        MicroTalkWriter speech[2] = {MicroTalkWriter(s), MicroTalkWriter(s)};
        for (int round = 0; round < 24; ++round) {
            for (uint32_t more = s.Draw(4); more > 0; --more) {
                // A packet is read again only once the queue has gone round, and the ring is longer than that.
                Packet &packet = gArena.packet;
                packet.frames = int(1 + s.Draw(s.Draw(2) ? 700 : 40));
                packet.continues = player.nextId > 0 && s.Draw(2);
                for (int i = 0; i < channels; ++i) {
                    uint8_t *const at = gArena.samples + (player.nextId % 8 * 2 + i) * kPacketBytes;
                    packet.samples[i] = at;
                    // XA of the early revisions has two samples in front, speech a byte.
                    const int skipped = encoding == 1 && params.codecRevision <= 1 ? 4 : encoding == 2 ? 1 : 0;
                    if (player.queued[0] < player.capacity - 1)
                        WriteSound(s, speech[i], kCodecs[encoding], params.codecRevision, at + skipped, packet.frames,
                                   packet.continues);
                }
                refused += s.Check(0xe7cef, &SubmitPacket, 1, &packet) == kStatusQueueFull;
            }
            const int frames = int(s.Draw(3) ? 256 : 1 + s.Draw(700));
            for (int i = 0; i < channels; ++i)
                silent += s.Check(functions.processAt, functions.process, Node<MixNode>(i), frames, Samples(0), Samples(1),
                                  0) == 0;
            s.Check(0xe7de2, &QueuedFrames, 1);
            if (s.Draw(3) == 0) s.Check(0xe7fc8, &DeliverPacketEvents);
        }
        for (int i = 0; i < channels; ++i) Destroy(s, functions, Node<MixNode>(i));
        // What is left, without a decoder.
        for (int round = 0; round < 3; ++round)
            for (int i = 0; i < channels; ++i) {
                s.Check(0xe7e32, &TakePacket, 1, i, s.Out<int>(), s.Out<int>() + 1);
                s.Check(0xe7f88, &PacketFramesPlayed, 1, i, int(s.Draw(700)));
            }
    }
    fuzz::RequireOccurred(ctx, "a player had no packets left", silent, 200);
    fuzz::RequireOccurred(ctx, "a queue was full", refused, 20);
}

} // namespace ea_mixer_test
