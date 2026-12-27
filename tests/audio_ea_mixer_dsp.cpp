// Differential tests for the inner parts of EA's iSND mixer: the kernels, the nodes and the stretcher.
// audio_ea_mixer_decoders.cpp has the decoders, audio_ea_mixer_fixture.h the comparison.
//
// Narrowings (what no caller asks for):
// - 0xee15d: a multiple of 4 frames, as in every block of the mixer: 0xee1a9 moves 2 or 4 at a time.
// - 0xef830: fractions are even (0xee445 gives multiples of 0x10000): 0xef861 drops the lowest
//   bit at every step.
// - 0xeeb70: at least one sample: 0xeeb8e makes one before 0xeeb9f looks at the count.
// - 0xed870: at least one sample: for none 0xed896 converts the 8 in front of both buffers. No caller passes 0.
// - 0xedd31: not when a buffer has to grow for needed % 64 of 62 or 63: ours makes it larger, since 0xedd9b leaves no
//   room for the two spare samples of 0xeddc1, and for 63 the last one lies past the block. EaMixer_StreamBuffer checks ours.
// - 0xeda69: a hint in a stream is at most half a block: 0xedb2a would copy less than nothing beyond.
#include "audio_ea_mixer_fixture.h"

namespace ea_mixer_test {

// ---- kernels ----

DIFF_TEST(EaMixer_Kernels, 0xed750)
{
    Session s(ctx);
    s.label = "kernels";
    for (const uint32_t seed : fuzz::Seeds(300)) {
        if (!s.Reset(seed)) break;
        for (int i = 0; i < 3; ++i) FillSamples(s, gArena.floats[i], kFloats, 0.7f);
        const int count = int(s.Draw(3) ? 1 + s.Draw(40) : 1 + s.Draw(600));
        const float gain = s.Unit() * 2.0f - 0.5f;
        const int added = s.Draw(8) ? count : 0;
        s.Check(0xed750, &MixAdd, added, gain, Samples(0) + 16, Samples(1) + 16);
        s.Check(0xed7d0, &MixAddSse, added, gain, Samples(0) + 16, Samples(1) + 16);
        s.Check(0xebb10, &Ramp, s.Unit(), s.Unit(), Samples(0), Samples(1));
        gArena.floats[3][0] = s.Unit() * 30000.0f - 15000.0f;
        s.Check(0xeba25, &FadeOutTail, gArena.floats[3], Samples(1));

        const int16_t *const words = reinterpret_cast<const int16_t *>(gArena.samples);
        s.Check(0xe975d, &CopyBytes, Samples(1) + 7, words, size_t(s.Draw(300)));
        s.Check(0xed870, &ConvertSigned16, count, words + s.Draw(20), Samples(0));
        s.Check(0xef737, &BuildByteSamples);
        s.Check(0xf1100, &ConvertSigned8, count, gArena.samples + s.Draw(20), Samples(0));
        uint8_t *const order = s.Out<uint8_t>();
        for (int i = 0; i < kMaxChannels; ++i) order[i] = uint8_t(s.Draw(kMaxChannels));
        s.Check(0xee15d, &Interleave, int(1 + s.Draw(75)) * 4, int(1 + s.Draw(7)), order, words,
                reinterpret_cast<int16_t *>(Samples(1)));
        s.Check(0xed610, &WriteBigEndian, s.Out<uint8_t>() + 1, s.rng(), int(s.Draw(5)));

        using Resample = void(__cdecl *)(int, const float *, float *, int *, uint32_t *, int, uint32_t);
        constexpr struct {
            uint32_t rva;
            Resample ours;
        } kResamplers[] = {{0xefad0, &ResampleLinear},
                           {0xefba0, &ResampleLinearSse},
                           {0xef761, &ResampleCubic},
                           {0xef830, &ResampleCubicSse}};
        for (const auto &resampler : kResamplers) {
            int *const position = s.Out<int>();
            uint32_t *const fraction = &gArena.out[1];
            *position = int(s.Draw(3));
            *fraction = s.rng() & (s.Draw(2) ? 0xfffffffe : 0xffff0000);
            const int frames = int(s.Draw(4) ? 1 + s.Draw(256) : s.Draw(6));
            s.Check(resampler.rva, resampler.ours, frames, Samples(0), Samples(1), position, fraction, int(s.Draw(5)),
                    s.rng() & (s.Draw(2) ? 0xfffffffe : 0xffff0000));
        }
    }
}

// ---- the nodes of effects and channels ----

namespace {

MixNode *SetUpSource(Session &s)
{
    MixNode *const source = Node<MixNode>(7);
    source->process = &FakeSource;
    gSource.stopRate = s.Draw(3) ? 12 : 0;
    return source;
}

} // namespace

DIFF_TEST(EaMixer_Nodes, 0xecef1)
{
    Session s(ctx, kHeapBytes);
    s.label = "nodes";
    for (const uint32_t seed : fuzz::Seeds(150)) {
        if (!s.Reset(seed)) break;
        SetUpHeap(s);
        for (float(&buffer)[kFloats] : gArena.floats) FillSamples(s, buffer, kFloats, 0.7f);
        MixNode *const source = SetUpSource(s);
        gSource.shortRate = 5;

        BusInputNode &busInput = *Node<BusInputNode>(0);
        s.Check(0xecc7c, &SetBusInput, &busInput, Samples(2));

        SplitNode &split = *Node<SplitNode>(1);
        InitializeSplit(&split);
        SumNode &sum = *Node<SumNode>(2);
        InitializeSum(&sum);
        sum.inputs[0] = sum.inputs[1] = source;
        GainNode &gain = *Node<GainNode>(3);
        InitializeGain(&gain);
        gain.gain = s.Unit() * 2.0f;
        AllpassNode &allpass = *Node<AllpassNode>(4);
        InitializeAllpass(&allpass);
        const AllpassParams allpassParams = {int(s.Draw(256)), 44100 * 256, s.Between(1, 40) * 256};
        SetAllpass(&allpass, &allpassParams);
        FillSamples(s, allpass.line, allpass.length);
        ResonatorNode &resonator = *Node<ResonatorNode>(5);
        InitializeResonator(&resonator);
        const ResonatorParams resonatorParams = {s.Between(s.Draw(4) ? 20 : 0, 12000) * 256, 22050 * 256,
                                                 s.Between(10, s.Draw(4) ? 5000 : 20000) * 256, s.Between(-300, 300)};
        SetResonator(&resonator, &resonatorParams);
        FirNode &fir = *Node<FirNode>(6);
        InitializeFir(&fir);
        const FirCutoffParams firParams = {s.Between(20, 9000) * 256, 22050 * 256};
        SetFirHighpass(&fir, &firParams);
        FillSamples(s, fir.filter.history, 8);
        OnePoleNode &onePole = *reinterpret_cast<OnePoleNode *>(gArena.nodes[0] + 0x100);
        InitializeOnePole(&onePole);
        const OnePoleParams onePoleParams = {s.Between(20, 20000) * 256, 44100 * 256, s.Between(0, 300)};
        SetOnePole(&onePole, &onePoleParams);
        MixNode &output = *reinterpret_cast<MixNode *>(gArena.nodes[0] + 0x200);
        InitializeOutput(&output);

        // A node whose source isn't connected works on what is in scratch.
        const auto connect = [&](MixNode &node) { node.next = s.Draw(4) ? source : nullptr; };
        for (int round = 0; round < 6; ++round) {
            const int frames = int(1 + s.Draw(32)) * 16, port = int(1 + s.Draw(6));
            float *const scratch = Samples(0), *const out = Samples(1);
            s.Check(0xecc50, &ProcessBusInput, &busInput, int(1 + s.Draw(100)), scratch, out, port);
            split.next = source;
            s.Check(0xece0b, &ProcessSplit, &split, frames, scratch, out, port);
            s.Check(0xece0b, &ProcessSplit, &split, frames, scratch, out, port);
            s.Check(0xecef1, &ProcessSum, &sum, frames, scratch, out, port);
            for (MixNode *node : {static_cast<MixNode *>(&gain), static_cast<MixNode *>(&allpass),
                                  static_cast<MixNode *>(&resonator), static_cast<MixNode *>(&fir),
                                  static_cast<MixNode *>(&onePole), &output})
                connect(*node);
            s.Check(0xed18a, &ProcessGain, &gain, frames, scratch, out, port);
            s.Check(0xed059, &ProcessAllpass, &allpass, frames, scratch, out, port);
            s.Check(0xed2b9, &ProcessResonator, &resonator, frames, scratch, out, port);
            s.Check(0xed3dd, &ProcessFir, &fir, frames, scratch, out, port);
            s.Check(0xed4cb, &ProcessFirLowpass, &fir, frames, scratch, out, port);
            s.Check(0xed56d, &ProcessOnePole, &onePole, frames, scratch, out, port);
            FillSamples(s, scratch, 40, s.Draw(2) ? 1.3f : 0.99997f); // some out of range
            s.Check(0xedeb7, &ProcessOutput, &output, frames, scratch, out, port);

            s.Check(0xecf99, &RunAllpass, &allpass, 0, scratch, out);
            const int count = int(1 + s.Draw(70));
            s.Check(0xed210, &RunResonator, &resonator, count, scratch, out);
            s.Check(0xee8ce, &RunFir, &fir.filter, count, scratch, out);
            s.Check(0xeeb70, &RunOnePole, &onePole.filter, count, scratch, out);
        }
        s.Check(0xecea9, &FreeNodeBlock, &split);
        sum.block = nullptr;
        s.Check(0xecea9, &FreeNodeBlock, &sum);
    }
}

DIFF_TEST(EaMixer_Resampler, 0xee445)
{
    Session s(ctx);
    s.label = "resampler";
    for (const uint32_t seed : fuzz::Seeds(400)) {
        if (!s.Reset(seed)) break;
        for (float(&buffer)[kFloats] : gArena.floats) FillSamples(s, buffer, kFloats, 0.7f);
        ResamplerNode &node = *Node<ResamplerNode>(0);
        const int features = int(s.Draw(2) * kCpuSse), highQuality = int(s.Draw(2));
        s.Check(0xee621, &InitializeResampler, &node, features, highQuality);
        node.next = SetUpSource(s);
        gSource.shortRate = 0;
        for (int round = 0; round < 8; ++round) {
            const int step = s.Draw(4) ? s.Between(1, s.Draw(3) ? 0x20000 : ResamplerNode::kMaxStep) : 0x10000;
            s.Check(0xee439, &SetResamplerStep, &node, step);
            const int frames = s.Draw(3) ? 256 : int(1 + s.Draw(15)) * 16;
            if (s.Draw(12) == 0) node.next = nullptr;
            s.Check(0xee445, &ProcessResampler, &node, frames, Samples(0), Samples(1), int(s.rng() & 7));
        }
    }
}

// ---- the stretcher ----

namespace {

// Whether the original gives the stream another buffer than ours (see the narrowing for 0xedd31).
bool BufferDiffers(const StreamNode &node, int needed)
{
    return needed * int(sizeof(float)) > node.bufferBytes && needed % 64 >= 62 &&
           node.bufferCapacity < needed / 64 * 64 + 128;
}

} // namespace

DIFF_TEST(EaMixer_Stream, 0xedd31)
{
    Session s(ctx, kHeapBytes);
    s.label = "stream";
    uint64_t grown = 0, waited = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        if (!s.Reset(seed)) break;
        SetUpHeap(s);
        for (float(&buffer)[kFloats] : gArena.floats) FillSamples(s, buffer, kFloats, 0.7f);
        uint8_t *const header = gArena.samples;
        header[1] = uint8_t(s.Draw(2) ? 1 + s.Draw(60) : 100 + s.Draw(156));
        PutBigEndian(header + 2, s.Draw(2) ? s.Draw(600) : s.Draw(20000), 4);
        for (int i = 6; i < 0x2000; ++i) header[i] = uint8_t(s.Draw(header[1] + 1u));

        // A player with some frames in its queue, for the streams that belong to one.
        Voices() = Node<Voice>(1);
        VoiceCount() = 1;
        Voices()[0].leader = -1;
        CurrentSettings().options.maxStreams = 1;
        PacketPlayers()[0] = reinterpret_cast<PacketPlayer *>(gArena.players[0]);
        PacketPlayers()[0]->voiceId = Voices()[0].id = 0x500;
        Initialized() = true;

        StreamNode &node = *Node<StreamNode>(0);
        const bool packets = s.Draw(3) == 0;
        s.Check(0xede31, &InitializeStream, &node, header, packets ? 0 : -1);
        node.packetPlayer = packets ? 0 : -1;
        FillSamples(s, node.kept, int(std::size(node.kept)));
        FillSamples(s, node.ready, int(std::size(node.ready)));
        MixNode *const source = SetUpSource(s);
        gSource.stopRate = s.Draw(3) ? 0 : 12;
        gSource.shortRate = 0;
        node.next = source;
        s.Check(0xedd1f, &SetStreamTempo, &node, s.Between(0x800, 0x2000));

        for (int round = 0; round < 12; ++round) {
            int frames = s.Draw(3) ? int(1 + s.Draw(s.Draw(3) ? 600 : 1000)) : 256;
            if (s.Draw(4) == 0) s.Check(0xedd1f, &SetStreamTempo, &node, s.Between(0x800, 0x2000));
            while (BufferDiffers(node, InputNeeded(&node, frames))) --frames;
            PacketPlayers()[0]->queuedFrames = int(s.Draw(4) ? 100000 : s.Draw(500));
            s.Check(0xedb96, &InputNeeded, &node, frames);
            const uint8_t *const buffer = node.buffer;
            const int made = s.Check(0xedd31, &ProcessStream, &node, frames, Samples(0), Samples(2), int(s.Draw(6)));
            waited += made == 0;
            grown += node.buffer != buffer;

            // Its parts, on a copy of the node.
            StreamNode &copy = *Node<StreamNode>(3);
            std::memcpy(&copy, &node, sizeof copy);
            const int count = node.blockFrames, offset = s.Between(-count + 1, count - 1);
            s.Compare(
                0xed8e2,
                [&] {
                    Call(RegisterCall{.ecx = Word(offset), .count = 4,
                        .stack = {Word(Samples(3)), Word(Samples(4)), Word(Samples(5)), Word(count)},
                        .function = GameAddress<void>(0xed8e2)});
                },
                [&] { CrossFade(offset, Samples(3), Samples(4), Samples(5), count); });
            const uint8_t **const deltas = s.Out<const uint8_t *>();
            *deltas = header + 6;
            float *const position = reinterpret_cast<float *>(&gArena.out[1]);
            *position = float(s.Between(-count, count));
            const float tempo = float(s.Between(0x800, 0x2000)) / 4096.0f;
            for (int i = 0; i < 4; ++i)
                s.Compare(
                    0xed973,
                    [&] {
                        return int(Call(RegisterCall{.ecx = Word(position), .edi = Word(deltas),
                            .count = 2, .stack = {Word(count), Word(tempo)}, .function = GameAddress<void>(0xed973)}));
                    },
                    [&] { return NextOffset(deltas, position, count, tempo); });
            const float **const in = s.Out<const float *>() + 2;
            *in = Samples(3);
            copy.keptFrames = int(s.Draw(2)) * count;
            s.Compare(
                0xeda69,
                [&] {
                    Call(RegisterCall{.esi = Word(&copy), .edi = Word(offset), .count = 1,
                        .stack = {Word(in)}, .function = GameAddress<void>(0xeda69)});
                },
                [&] { LoadBlock(&copy, offset, in); });
            float **const out = s.Out<float *>() + 3;
            int *const wanted = reinterpret_cast<int *>(&gArena.out[4]);
            *out = Samples(4);
            *wanted = int(s.Draw(800));
            for (int i = 0; i < 2; ++i)
                s.Compare(
                    0xedb53,
                    [&] {
                        return int(Call(RegisterCall{.ebx = Word(out), .esi = Word(&copy),
                            .count = 1, .stack = {Word(wanted)}, .function = GameAddress<void>(0xedb53)}));
                    },
                    [&] { return TakeReady(&copy, out, wanted); });
            copy.framesLeft = int(s.Draw(3000));
            s.Check(0xedc4e, &Stretch, &copy, int(s.Draw(500)), Samples(1), Samples(5));
        }
        s.Check(0xede0b, &FreeStream, &node);
        s.Check(0xede0b, &FreeStream, &node);
        void **const block = s.Out<void *>();
        int *const capacity = reinterpret_cast<int *>(&gArena.out[1]);
        *block = nullptr;
        *capacity = 0;
        const int size = int(1 + s.Draw(8));
        for (int i = 0; i < 3; ++i) s.Check(0xeeba9, &GrowArray, block, capacity, int(s.Draw(300)), size);
    }
    fuzz::RequireOccurred(ctx, "a stream needed a buffer of its own", grown, 5);
    fuzz::RequireOccurred(ctx, "a stream waited for packets", waited, 20);
}

// A buffer of the stream's own holds what it asks of the source and the two spare samples in front, whatever the size.
DIFF_TEST(EaMixer_StreamBuffer, 0xedd31)
{
    constexpr int kFirst = StreamNode::kBufferBytes / int(sizeof(float)) + 1, kSpareSamples = 2;
    Session s(ctx, kHeapBytes);
    s.label = "stream buffer";
    for (int needed = kFirst; needed < kFirst + 128; ++needed) {
        if (!s.Reset(uint32_t(needed))) break;
        SetUpHeap(s);
        // At its own tempo a stream reads just what it hands out.
        uint8_t *const header = gArena.samples;
        header[1] = 40;
        PutBigEndian(header + 2, uint32_t(needed), 4);
        StreamNode &node = *Node<StreamNode>(0);
        s.Check(0xede31, &InitializeStream, &node, header, -1);
        node.next = SetUpSource(s);
        gSource.stopRate = gSource.shortRate = 0;
        if (s.Check(0xedb96, &InputNeeded, &node, needed) != needed) ctx.Fail("%d samples: reads another count", needed);
        const int made = BufferDiffers(node, needed)
                             ? ProcessStream(&node, needed, Samples(0), Samples(2), 0)
                             : s.Check(0xedd31, &ProcessStream, &node, needed, Samples(0), Samples(2), 0);
        if (made != needed) ctx.Fail("%d samples: made %d", needed, made);
        if (node.bufferCapacity < needed + kSpareSamples)
            ctx.Fail("%d samples and %d spare ones in a buffer for %d", needed, kSpareSamples, node.bufferCapacity);
    }
}

} // namespace ea_mixer_test
