// Differential tests for EA's iSND mixer (src/audio/EaSoundMixer*.cpp, hooks EaSoundMixerL0): its setup, voices and
// effects. audio_ea_mixer_dsp.cpp tests the nodes and inner loops, audio_ea_mixer_decoders.cpp the
// decoders, audio_ea_mixer_play.cpp the playing.
//
// The library's state is a handful of globals of the image and the work buffer its own heap lives in, so every
// comparison is the same (Check): run the original, keep all of that memory, the result and the log of the fakes, put
// the memory back, run ours, and compare everything bit for bit. The original's state is what the next step goes on
// with. Both sides work on the same addresses, so pointers compare as they are; one of our functions that the library
// stores counts as the original's (Canonical).
//
// The memory outside our reach is faked: DirectSound's device and buffers, the Win32 calls (through the import table),
// atexit, and the lock functions the library calls through its own pointers. The pointers the library stores
// on the way are the original's, so what is reached through one of them is the original's code on both sides; the other
// files test it.
//
// Not compared (both sides may differ there):
// - 0xe8c46: VoiceChannels::unidentified10, which StartVoice copies from a part of its stack it never wrote
//   (0xeca2f reads StartParams::unidentified5c); the direct test of 0xeca02 compares it.
// - 0xe979b: the channel mask of a wave format that isn't for four or six channels: only 0xe97f5 and 0xe9804 write it.
// - 0xe9c68: the padding after MixerSetup (0x10ff8c3), which 0xec2a8 copies from the stack.
// - 0xed71d: the byte of leaf 1 that names the processor the thread happens to run on; 0xed730 stores it as it comes.
//
// Narrowings (states the game doesn't reach; ours guards them):
// - 0xe887e: no null `modes` once the device was probed: 0xe8899 writes through it.
// - 0xebfb2: no sample encoding outside the library's list: 0xec04b reads whatever lies before the decoder tables.
// - 0xeadfe: only an effect that is loaded is removed: 0xeae21 reads the first effect of the bus without a check.
// - 0xe9148: a device that starts has at least one speaker layout: without, 0xe940a writes through a null pan table.
// - 0xeb551: a group without a leader reads the voice before the first (0xeb5dc); the bytes there are 0 here.
// - 0xed63d: there is at least one output: 0xed650 reads the row before the table for none.
// - 0xe779d: on a full heap only ours is run: 0xe77b4 clears the new bus through a null pointer.
#include "code_patch.h"
#include "difftest.h"
#include "audio_ea_mixer_fixture.h"

namespace ea_mixer_test {

// ---- arithmetic, lists and filters ----

DIFF_TEST(EaMixer_Arithmetic, 0xecb21)
{
    Session s(ctx);
    s.label = "arithmetic";
    s.Reset(0);
    for (int error = -25; error <= 5; ++error) s.Check(0xe73e4, &MapError, error);
    for (int value = -3; value < 2000; ++value) s.Check(0xefda1, &IntegerSqrt, value);
    s.Check(0xef737, &BuildByteSamples);
    for (int layout = 1; layout <= kMaxChannels; ++layout)
        for (int outputs = 1; outputs <= kMaxChannels; ++outputs)
            for (int speaker = 1; speaker <= kMaxChannels; ++speaker)
                s.Check(0xea424, &EffectPort, layout, outputs, speaker);
    for (int outputs = 1; outputs <= kMaxChannels; ++outputs)
        for (int speaker = -2; speaker <= 7; ++speaker) {
            OutputCount() = uint8_t(outputs);
            s.Check(0xed63d, &OutputForSpeaker, speaker);
        }
    for (int cents = -4900; cents <= 4900; cents += 7) s.Check(0xe8e02, &CentsToRatio, cents);
    for (const int cents : {-14400, -2401, -2400, -2399, -1201, -1200, -1199, -1, 0, 1, 1199, 1200, 1201, 2399, 2400,
                            12000})
        s.Check(0xe8e02, &CentsToRatio, cents);

    for (const uint32_t seed : fuzz::Seeds(400)) {
        if (!s.Reset(seed)) break;
        const float angle = float(s.Between(-20000, 60000)) * 0.001f;
        s.Check(0xecb21, &Cosine, angle);
        s.Check(0xecb9d, &Sine, angle);
        s.Check(0xecb21, &Cosine, float(s.Draw(9)) * 0.7853982f);
        s.Check(0xecb9d, &Sine, float(s.Draw(9)) * 0.7853982f);
        s.Check(0xee839, &SqrtOfOnePlus, s.Unit() * 2.0f - 1.0f);
        const int rate = s.Between(4000, 48000), ms = s.Between(-20, 200);
        s.Check(0xefdb9, &PrimeDelay, rate, ms);
        s.Check(0xee81f, &DelayLength, rate, s.Between(-20, 2000));
        gArena.packetControls.tempo = uint16_t(s.Draw(2) ? s.rng() : s.Draw(5) - 2 + (s.Draw(2) ? 0x800 : 0x2000));
        s.Check(0xeb756, &ClampTempo, &gArena.packetControls);
        s.Check(0xeccad, &ReadBigEndian, gArena.samples + s.Draw(1000), int(s.Draw(5)));
        PutBigEndian(gArena.samples, 0x7fffff + s.Draw(2), 3);
        s.Check(0xeccad, &ReadBigEndian, gArena.samples, 3);
        s.Check(0xe923f, &PanBetween, s.Out<float>(), float(s.Draw(8) * 45), float(s.Draw(8) * 45 + 1),
                float(s.Draw(256)) * 1.40625f);
        s.Check(0xe78fe, &PacketPlayerSize, int(s.Draw(300)));
        s.Check(0xecb06, &SetEffectTableBase, s.rng());
        s.Check(0xeafd0, &ClearMemory, gArena.samples + s.Draw(20), s.Between(-3, 70));
    }
}

DIFF_TEST(EaMixer_NodeLists, 0xecd01)
{
    Session s(ctx);
    s.label = "lists";
    uint64_t middle = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        if (!s.Reset(seed)) break;
        MixNode **const list = s.Out<MixNode *>();
        *list = nullptr;
        bool linked[8] = {};
        for (int step = 0; step < 30; ++step) {
            const int index = int(s.Draw(8));
            MixNode *const node = Node<MixNode>(index);
            if (!linked[index]) {
                node->order = uint16_t(s.Draw(5) * 40);
                s.Check(0xecd01, &InsertNode, list, node);
                linked[index] = true;
                middle += *list != node;
            } else {
                s.Check(0xecd41, &RemoveNode, list, node);
                linked[index] = false;
            }
            const int other = int(s.Draw(8)); // one that isn't in the list
            if (!linked[other] && *list) s.Check(0xecd41, &RemoveNode, list, Node<MixNode>(other));
        }
        for (int i = 0; i < 4; ++i) s.Check(0xecc92, &InitializeBusInput, Node<BusInputNode>(i));
        for (int i = 0; i < 12; ++i)
            s.Check(0xecd85, &ConnectNodes, Node<MixNode>(int(s.Draw(4))), Node<MixNode>(int(s.Draw(4))),
                    int(s.Draw(4)), int(s.Draw(4)));
    }
    fuzz::RequireOccurred(ctx, "a node was inserted after another", middle, 100);
}

DIFF_TEST(EaMixer_Filters, 0xee94f)
{
    constexpr int kFilterHeap = 0xc000; // room for a delay line of 200 ms at 48 kHz
    Session s(ctx, kFilterHeap);
    s.label = "filters";
    const auto freshNode = [&](auto *node) { // with none of what the node before left there
        for (uint8_t &byte : gArena.nodes[0]) byte = uint8_t(s.rng());
        return node;
    };
    for (const uint32_t seed : fuzz::Seeds(300)) {
        if (!s.Reset(seed)) break;
        s.Check(0xecebc, &InitializeSplit, freshNode(Node<SplitNode>(0)));
        s.Check(0xecf6e, &InitializeSum, freshNode(Node<SumNode>(0)));
        s.Check(0xedf2c, &InitializeOutput, freshNode(Node<MixNode>(0)));
        s.Check(0xee621, &InitializeResampler, freshNode(Node<ResamplerNode>(0)), int(s.Draw(8)), int(s.Draw(3)));
        s.Check(0xee439, &SetResamplerStep, Node<ResamplerNode>(0), int(s.rng()));
        s.Check(0xedd1f, &SetStreamTempo, Node<StreamNode>(1), s.Between(0, 0x3000));
        s.Check(0xee8a2, &ClearFirHistory, Node<FirFilter>(3));

        const int rate = s.Between(8000, 48000) * 256 + int(s.Draw(256));
        const auto frequency = [&] { return s.Between(1, rate >> 9) * 256 + int(s.Draw(256)); };
        const int gain = s.Between(-300, 600);

        *Node<GainParams>(7) = {gain};
        s.Check(0xed1d6, &InitializeGain, freshNode(Node<GainNode>(0)));
        s.Check(0xed1fc, &SetGain, Node<GainNode>(0), Node<GainParams>(7));

        *Node<OnePoleParams>(7) = {frequency(), rate, gain};
        s.Check(0xed5b0, &InitializeOnePole, freshNode(Node<OnePoleNode>(0)));
        s.Check(0xed5d6, &SetOnePole, Node<OnePoleNode>(0), Node<OnePoleParams>(7));

        *Node<ResonatorParams>(7) = {frequency(), rate, frequency() / 8, gain};
        s.Check(0xed2ff, &InitializeResonator, freshNode(Node<ResonatorNode>(0)));
        s.Check(0xed32f, &SetResonator, Node<ResonatorNode>(0), Node<ResonatorParams>(7));

        *Node<FirCutoffParams>(7) = {frequency(), rate};
        s.Check(0xed426, &InitializeFir, freshNode(Node<FirNode>(0)));
        s.Check(0xed499, &SetFirHighpass, Node<FirNode>(0), Node<FirCutoffParams>(7));
        s.Check(0xed50e, &InitializeFirLowpass, freshNode(Node<FirNode>(0)));
        s.Check(0xed539, &SetFirLowpass, Node<FirNode>(0), Node<FirCutoffParams>(7));
        *Node<FirBandParams>(7) = {frequency(), frequency(), rate};
        s.Check(0xed451, &SetFirBandpass, Node<FirNode>(0), Node<FirBandParams>(7));

        FirFilter &filter = *Node<FirFilter>(3);
        filter.lowCutoff = s.Unit() * 1.1f;
        filter.highCutoff = s.Unit();
        s.Check(0xee94f, &DesignFir, &filter, int(s.Draw(6)));

        s.Check(0xea273, &InitializeHeap, gArena.heap, kFilterHeap);
        MixerHeap()->last = 0;
        *Node<AllpassParams>(7) = {int(s.Draw(256)), rate, s.Between(0, 200) * 256};
        s.Check(0xed0ef, &InitializeAllpass, freshNode(Node<AllpassNode>(0)));
        s.Check(0xed11a, &SetAllpass, Node<AllpassNode>(0), Node<AllpassParams>(7));
        s.Check(0xed11a, &SetAllpass, Node<AllpassNode>(0), Node<AllpassParams>(7));
        s.Check(0xed0d2, &FreeAllpass, Node<MixNode>(0));
        Node<AllpassNode>(0)->line = s.Out<float>();
        s.Check(0xed0d2, &FreeAllpass, Node<MixNode>(0));
    }
}

// ---- the heap ----

DIFF_TEST(EaMixer_Heap, 0xea2ce)
{
    Session s(ctx, 0x3100);
    s.label = "heap";
    uint64_t refused = 0, reused = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        if (!s.Reset(seed)) break;
        s.Check(0xecc2c, &HeapPercentUsed);
        const int size = s.Between(0x400, 0x3000) & ~3;
        uint8_t *const buffer = gArena.heap + s.Draw(5) * 4;
        s.Check(0xeafd0, &ClearMemory, buffer, size);
        s.Check(0xea273, &InitializeHeap, buffer, size);
        Initialized() = true;
        void *highest = nullptr;
        for (int step = 0; step < 60; ++step) {
            const Heap &heap = *MixerHeap();
            if (s.Draw(5) < 3) {
                void *const block = s.Check(0xea2ce, &HeapAllocate, s.Between(0, s.Draw(8) ? 0x180 : size));
                refused += block == nullptr;
                reused += block && block < highest;
                highest = (std::max)(highest, block);
            } else if (heap.last < 0 && s.Draw(8)) {
                s.Check(0xea3d0, &isnd::HeapFree, heap.base + heap.blocks[-int(s.Draw(uint32_t(-heap.last)))].offset);
            } else {
                s.Check(0xea3d0, &isnd::HeapFree, heap.base + s.Draw(uint32_t(size)) * 2 + 1);
            }
            s.Check(0xea2c9, &HeapUsage);
            s.Check(0xecc2c, &HeapPercentUsed);
            int *const range = s.Out<int>();
            range[0] = int(s.Draw(uint32_t(size) + 0x100));
            range[1] = s.Between(-0x100, size);
            s.Check(0xea252, &ClampToHeap, range, range + 1);
        }
    }
    fuzz::RequireOccurred(ctx, "the heap was full", refused, 20);
    fuzz::RequireOccurred(ctx, "a gap was used again", reused, 100);
}

// ---- settings, processor and Win32 calls ----

void RandomOptions(Session &s, Options &options)
{
    options.channels = uint8_t(s.Draw(8));
    options.subwoofers = uint8_t(s.Draw(3) ? 0 : s.Draw(3));
    options.sampleRate = uint16_t(s.Draw(3) ? s.rng() : s.Draw(2) ? 11025 : 48000);
    options.voices = uint8_t(s.rng());
    options.maxStreams = uint8_t(s.Draw(40));
    options.codecCount = uint8_t(s.Draw(12));
    for (uint16_t &codec : options.codecs) codec = uint16_t(s.Draw(3) ? s.rng() & 0x7ff : 0);
    constexpr float kIntervals[] = {-1.0f, 0.0f, 9.5f, 10.0f, 33.3f, 100.0f, 101.0f, 400.0f};
    options.serviceInterval = kIntervals[s.Draw(8)];
    options.useSse = uint8_t(s.Draw(3));
}

DIFF_TEST(EaMixer_Settings, 0xe8978)
{
    Session s(ctx);
    s.label = "settings";
    uint64_t probed = 0, accepted = 0;
    for (const uint32_t seed : fuzz::Seeds(250)) {
        if (!s.Reset(seed)) break;
        gFailRate = s.Draw(2) ? s.Draw(4) * 6 : 0;
        gWindows95 = s.Draw(4) == 0;
        uint8_t *const modes = s.Out<uint8_t>();
        s.Check(0xe8878, &CapsProbed);
        switch (s.Draw(5)) { // which call probes the device first
        case 0: s.Check(0xe887e, &ProbeCaps, modes); break;
        case 1: s.Check(0xe887e, &ProbeCaps, nullptr); break;
        case 2: s.Check(0xe894d, &QueryModes, &gArena.settings, modes); break;
        case 3: s.Check(0xe8969, &ProbeCapsOnly); break;
        default: break;
        }
        s.Check(0xe8f6b, &GetSettings, &gArena.settings);
        s.Check(0xe8f6b, &GetSettings, &gArena.settings);
        s.Check(0xe8878, &CapsProbed);
        probed += CurrentSettings().caps.maxChannels == 5;
        s.Check(0xe887e, &ProbeCaps, modes);
        s.Check(0xe894d, &QueryModes, &gArena.settings, modes);

        for (int step = 0; step < 12; ++step) {
            Initialized() = s.Draw(4) == 0;
            const uint32_t device = s.Draw(5) ? 0 : 1, mode = s.Draw(kOutputModeCount);
            switch (s.Draw(14)) {
            case 0: s.Check(0xe7442, &SetMaxStreams, s.Draw(50)); break;
            case 1: s.Check(0xe746e, &QueryOutputMode, mode, modes); break;
            case 2: accepted += s.Check(0xe74b2, &SetOutputMode, mode) == 0; break;
            case 3: s.Check(0xe74f7, &GetOutputMode, gArena.out); break;
            case 4: s.Check(0xe7506, &ClampSampleRate, device, s.Between(-5, 100000), s.Out<int>()); break;
            case 5: s.Check(0xe754c, &SetSampleRate, device, s.Between(0, 100000)); break;
            case 6: s.Check(0xe75ab, &GetSampleRate, device, gArena.out); break;
            case 7: s.Check(0xe75e1, &GetDeviceMaxVoices, device, gArena.out); break;
            case 8: s.Check(0xe7617, &SetVoiceCount, device, s.Draw(300)); break;
            case 9: s.Check(0xe7668, &GetVoiceCount, device, gArena.out); break;
            case 10: s.Check(0xe8b8f, &ApplyOutputMode, &gArena.settings, mode); break;
            case 11:
                s.Check(0xe8f6b, &GetSettings, &gArena.settings);
                RandomOptions(s, gArena.settings.options);
                s.Check(0xe8fe0, &ApplySettings, &gArena.settings);
                break;
            case 12:
                RandomOptions(s, CurrentSettings().options);
                CurrentSettings().caps.allowsOption1a = uint8_t(s.Draw(2));
                CpuFeatures() = uint8_t(s.Draw(8));
                s.Check(0xe8978, &ValidateOptions);
                break;
            default: {
                RandomOptions(s, CurrentSettings().options);
                gArena.sampleFormat.codecBits = uint16_t(s.Draw(4) ? s.rng() & 0x7ff : 0);
                int *const index = s.Out<int>();
                *index = 0;
                for (int i = 0; i < 4; ++i) s.Check(0xeb6e1, &NextCodec, index, &gArena.sampleFormat);
                break;
            }
            }
            s.Check(0xe7779, &GetEffectBusCount, gArena.out);
            s.Check(0xe7788, &SetEffectBusCount, s.Draw(6));
            s.Check(0xe8863, &GetVoiceRange, 0, s.Out<int>(), s.Out<int>() + 1);
            s.Check(0xebfa8, &SetResampleQuality, uint8_t(s.rng()));
        }
        s.Check(0xe7748, &SetWorkBuffer, s.Draw(3), gArena.heap, uint32_t(kHeapBytes));
    }
    fuzz::RequireOccurred(ctx, "a 5.1 device was found", probed, 50);
    fuzz::RequireOccurred(ctx, "an output mode was accepted", accepted, 20);
}

DIFF_TEST(EaMixer_System, 0xeb999)
{
    Session s(ctx);
    s.label = "system";
    for (const uint32_t seed : fuzz::Seeds(60)) {
        if (!s.Reset(seed)) break;
        gWindows95 = seed % 2 == 0;
        gRunningPolls = s.Draw(4);
        s.Check(0xeb999, &DetectCpuFeatures);
        s.Check(0xed700, &HasCpuid);
        for (const uint32_t leaf : {0u, 1u, 0x80000000u, 0x80000001u})
            s.Compare(
                0xed71d,
                [&] {
                    ctx.Original<void(__cdecl *)(uint32_t *, uint32_t)>(0xed71d)(gArena.out, leaf);
                    if (leaf == 1) gArena.out[1] &= 0xffffff;
                },
                [&] {
                    QueryCpuid(gArena.out, leaf);
                    if (leaf == 1) gArena.out[1] &= 0xffffff;
                });
        s.Check(0xe8f31, &CreateMixerMutex);
        s.Check(0xe8f4f, &WaitForMixerMutex);
        s.Check(0xe7358, &DefaultEnterLock);
        s.Check(0xe8f42, &CloseMixerMutex);
        s.Check(0xe7362, &EnterCritical);
        s.Check(0xe7370, &LeaveCritical);
        s.Check(0xe9993, &CooperativeWindow);
        s.Check(0xea16a, &StartMixerThread);
        s.Check(0xe9780, &StopMixerThread);
        s.Check(0xe9780, &StopMixerThread);
        s.Check(0xeafb7, &InstallMixTap);
        s.Check(0xe7768, &SetMixCallback, s.Draw(2) ? &LogMix : nullptr);
        s.Check(0xee05f, &SetDecoderCopy, reinterpret_cast<CopyFn>(s.rng()));
        s.Check(0xee06b, &SetDecoderAllocate, reinterpret_cast<AllocateFn>(s.rng()));
        s.Check(0xee075, &SetDecoderFree, reinterpret_cast<FreeFn>(s.rng()));
        s.Check(0xee01d, &RegisterSigned8Decoders);
        s.Check(0xedfe0, &RegisterSigned16Decoders);
        s.Check(0xedfa0, &RegisterXaDecoders);
        s.Check(0xedf3b, &RegisterMicroTalkDecoders);
        CpuFeatures() = uint8_t(s.rng());
        CurrentMixer().interleaved = uint8_t(s.Draw(3));
        CurrentMixer().outputs = uint8_t(1 + s.Draw(kMaxChannels));
        s.Check(0xebf5d, &ChooseKernels);

        // Timed callbacks run once for each mix time, and may take themselves off the list.
        const int count = int(s.Draw(4));
        TimedCallbacks() = count ? &gArena.timed[0] : nullptr;
        for (int i = 0; i < count; ++i)
            gArena.timed[i] = {i + 1 < count ? &gArena.timed[i + 1] : nullptr, 0,
                               i == 0 && s.Draw(2) ? &UnlinkTimed : &LogTimed, &gArena.timed[i]};
        MixTime() = s.Draw(2);
        TimedCallbacksTime() = 0;
        s.Check(0xe71af, &RunTimedCallbacks);
        s.Check(0xe71af, &RunTimedCallbacks);
    }
}

// ---- the device ----

DIFF_TEST(EaMixer_Device, 0xe9c68)
{
    Session s(ctx, kHeapBytes);
    s.label = "device";
    uint64_t opened = 0, failed = 0;
    for (const uint32_t seed : fuzz::Seeds(250)) {
        if (!s.Reset(seed)) break;
        s.Check(0xe8f6b, &GetSettings, &gArena.settings);
        gFailRate = s.Draw(2) ? 2 + s.Draw(12) : 0;
        uint8_t *const out = s.Out<uint8_t>();
        PrimaryBuffer() = &gPrimary; // left over
        SecondaryBuffer() = &gSecondary;
        gNoFormats = s.Draw(8) == 0;
        s.Check(0xe9acb, &ProbeSoundDevice, out, s.Draw(3) ? out + 4 : nullptr);
        gNoFormats = false;

        s.Check(0xeafd0, &ClearMemory, gArena.heap, kHeapBytes);
        for (int i = 0; i < kMaxChannels; ++i) {
            OutputNodeLists()[i] = Node<MixNode>(0);
            OutputNodes()[i].order = uint16_t(s.rng());
            OutputNodes()[i].port = uint8_t(s.rng());
        }
        for (int i = 0; i <= kOutputCounters; ++i) OutputCounters()[i] = s.rng(); // and what follows them
        LongestServiceGap() = uint16_t(s.Draw(100));
        ServiceGapCountdown() = uint16_t(s.Draw(100));
        ServiceMargin() = s.Unit();
        s.Check(0xea273, &InitializeHeap, gArena.heap, kHeapBytes);
        s.SoilHeap();
        Options &options = CurrentSettings().options;
        constexpr uint8_t kChannels[] = {1, 2, 4, 5, 3};
        options.channels = kChannels[s.Draw(5)];
        options.subwoofers = options.channels == 5;
        options.sampleRate = uint16_t(s.Between(8000, 48000));
        options.voices = uint8_t(s.Draw(9));
        constexpr uint8_t kLatencies[] = {kLatencyDefault, kLatencyLong, kLatencyLongest, kLatencyShort, 7};
        options.latencyPreset = kLatencies[s.Draw(5)];
        CpuFeatures() = uint8_t(s.Draw(8));
        VoiceCount() = options.voices;
        EffectBusCount() = int(s.Draw(4));
        Recording() = s.Draw(3) == 0;
        StartRecording() = &LogHook<10>;
        StopRecording() = &LogHook<11>;
        ExitHandlerRegistered() = s.Draw(2) != 0;

        if (s.Draw(3) == 0) {
            const int status = s.Check(0xe9c68, &OpenSoundDevice, 0, true);
            if (status >= 0) {
                s.Check(0xe979b, &CreateOutputBuffer, int(1 + s.Draw(6)), s.Between(8000, 96000));
                // The service loop closes a device that stopped and opens it again with the mixer still up.
                s.Check(0xe98cb, &ReleaseSoundDevice, 0, false);
                if (s.Check(0xe9c68, &OpenSoundDevice, 0, false) >= 0) {
                    MixerThreadRunning() = s.Draw(2) != 0;
                    s.Check(0xe991c, &CloseSoundDevice, 0);
                }
            }
        } else {
            const int status = s.Check(0xea1d5, &StartDriver, 0);
            (status < 0 ? failed : opened) += 1;
            s.Check(0xe9aa8, &ShutDownDriver, 0);
        }
    }
    fuzz::RequireOccurred(ctx, "the device opened", opened, 40);
    fuzz::RequireOccurred(ctx, "the device failed", failed, 20);
}

// What the library registers to run at exit ends it.
DIFF_TEST(EaMixer_ExitHandler, 0xecc27)
{
    Session s(ctx, kHeapBytes);
    s.label = "exit handler";
    s.Reset(1);
    s.Check(0xe7748, &SetWorkBuffer, 0, gArena.heap, uint32_t(kHeapBytes));
    ExitHandlerRegistered() = false;
    gAtexitHandler = nullptr;
    s.Check(0xe7699, &Initialize, 0);
    ExitHandlerRegistered() = false;
    void (*const handler)() = gAtexitHandler; // ours: it registered last
    if (!handler || !IsInitialized()) return ctx.Fail("no exit handler was registered");
    s.Compare(0xecc27, [&] { ctx.Original<void(__cdecl *)()>(0xecc27)(); }, handler);
    if (IsInitialized()) ctx.Fail("the exit handler left the library running");
}

// ---- a whole library: voices and effects on it ----

struct Witness {
    uint64_t played = 0, packets = 0, stolen = 0, refused = 0, ended = 0;
    uint64_t effects = 0, levels = 0, groups = 0, failures = 0, probeFailures = 0;
};

class Library {
public:
    Library(Session &session, Witness &witness) : s(session), seen(witness) {}

    bool Start()
    {
        gFailRate = s.Draw(8) == 0 ? 3 : 0;
        seen.probeFailures += s.Check(0xe8f6b, &GetSettings, &gArena.settings) < 0;
        gFailRate = s.Draw(8) == 0 ? 4 : 0;
        AuthorText() = 'x';
        MasterVolume() = s.Unit();
        Recording() = s.Draw(2) != 0;
        StartRecording() = &LogHook<10>;
        StopRecording() = &LogHook<11>;
        CurrentMixCallback() = s.Draw(2) ? &LogMix : nullptr;
        s.Check(0xe7748, &SetWorkBuffer, 0, gArena.heap, uint32_t(kHeapBytes));
        s.Check(0xe7788, &SetEffectBusCount, 1 + s.Draw(4));
        constexpr uint32_t kModes[] = {kOutputMono, kOutputStereo, kOutputQuad, kOutput5Point1, kOutput5Point1};
        const uint32_t mode = kModes[s.Draw(5)];
        s.Check(0xe74b2, &SetOutputMode, mode);
        s.Check(0xe7617, &SetVoiceCount, 0, s.Draw(20) ? 1 + s.Draw(24) : 0);
        s.Check(0xe754c, &SetSampleRate, 0, s.Between(8000, 48000));
        s.Check(0xe7442, &SetMaxStreams, 1 + s.Draw(kPlayers));
        CurrentSettings().options.stealEqualPriority = uint8_t(s.Draw(2));
        CurrentSettings().options.leftAzimuth = 0xe100;
        CurrentSettings().options.rightAzimuth = 0x2100;
        CurrentSettings().options.centerAzimuth = 0x100;
        for (int i = 0; i < kShutdownHooks; ++i) ShutdownHooks()[i] = s.Draw(2) ? &LogHook<1> : nullptr;
        ShutdownPlayersHook() = s.Draw(2) ? &LogPlayers : nullptr;
        LateShutdownHook() = s.Draw(2) ? &LogHook<2> : nullptr;
        StreamShutdownHook() = s.Draw(2) ? &LogHook<3> : nullptr;
        for (auto &pending : {DeferredVoiceSettings(), DeferredRateSettings()})
            for (int i = 0; i < kDeferredSettings; ++i) pending[i] = {s.rng(), int(s.Draw(2))};
        s.Check(0xe901d, &StopLibrary); // refused
        s.Check(0xe7912, &CreatePacketPlayer, &LogReleased, &LogFrames, nullptr, gArena.players[0], 0x11cu);
        s.Check(0xe737d, &SetMasterVolume, 100);
        s.Check(0xe8811, &StopVoice, 0x100);
        if (CurrentSettings().caps.maxChannels == 0) gFailRate = 1; // no speaker layout: the device must not start
        if (s.Draw(2)) {
            CurrentSettings().options.codecCount = uint8_t(s.Draw(4));
            for (uint16_t &codec : CurrentSettings().options.codecs) codec = uint16_t(1 + s.Draw(0x7f));
            DeferredOutputMode() = {kOutputStereo, 1};
            DeferredRateSettings()[kDeferredSettings].pending = 1; // not one of them
            s.Check(0xe7699, &Initialize, 0);
        } else {
            s.Check(0xe8b8f, &ApplyOutputMode, &CurrentSettings(), mode);
            s.Check(0xe9148, &StartLibrary, gArena.heap, kHeapBytes, 0);
        }
        gFailRate = 0;
        if (!s.Check(0xe772c, &IsInitialized)) {
            ++seen.failures;
            return false;
        }
        s.Check(0xe9148, &StartLibrary, gArena.heap, kHeapBytes, 0); // already running
        s.Check(0xebfa8, &SetResampleQuality, uint8_t(s.Draw(2) ? 25 : 50 + s.Draw(3)));
        ServiceCallbackCount() = int8_t(s.Draw(3));
        ServiceCallbacks()[0] = &LogHook<4>;
        ServiceCallbacks()[1] = &LogHook<5>;
        for (int i = 0; i < kMaxPacketPlayers; ++i) PacketPlayers()[i] = nullptr;
        for (int i = 0; i < kPlayers; ++i)
            s.Check(0xe7912, &CreatePacketPlayer, &LogReleased, &LogFrames, &gArena.out[i], gArena.players[i],
                    uint32_t(sizeof gArena.players[i]) - s.Draw(40));
        return true;
    }

    void Step()
    {
        if (HeapRoom() < 0x18000) StopEverything();
        switch (s.Draw(13)) {
        case 0:
        case 1:
        case 2: Play(); break;
        case 3: Stop(); break;
        case 4: Service(); break;
        case 5: s.Check(0xe737d, &SetMasterVolume, int(s.Draw(128))); break;
        case 6: s.Check(0xebc4c, &SetOutputLowpass, s.Draw(3) ? s.Unit() : 1.0f); break;
        case 7:
        case 8:
        case 9: UseEffects(); break;
        case 10: UseVoice(); break;
        case 11: UseChannels(); break;
        default: LookUp(); break;
        }
    }

    void Finish()
    {
        if (!MixerHeap()) return; // the library never got as far as its heap
        if (s.Draw(2)) s.Check(0xe90b6, &AllocateVoices);
        if (s.Draw(4) == 0) {
            Recording() = true;
            StopRecording() = &LogHook<11>;
            MixerThreadRunning() = false;
            s.Check(0xebeb1, &ShutDownMixer);
        }
        if (s.Draw(2))
            s.Check(0xe7739, &Terminate);
        else
            s.Check(0xe901d, &StopLibrary);
    }

private:
    int HeapRoom()
    {
        const Heap &heap = *MixerHeap();
        const HeapBlock &last = heap.blocks[heap.last + 1];
        return heap.limit - last.offset - last.size;
    }
    int AnyVoice() { return int(s.Draw(uint32_t(VoiceCount()))); }
    // A leading voice that plays, or -1.
    int PlayingVoice()
    {
        const int start = VoiceCount() ? AnyVoice() : 0;
        for (int i = 0; i < VoiceCount(); ++i) {
            const int voice = (start + i) % VoiceCount();
            if (Voices()[voice].state == kVoicePlaying && Voices()[voice].id >= 0) return voice;
        }
        return -1;
    }

    void StopEverything()
    {
        for (int i = 0; i < VoiceCount(); ++i)
            if (Voices()[i].state == kVoicePlaying && Voices()[i].id >= 0) s.Check(0xe8b6f, &ReleaseVoice, i);
    }

    // Takes voices for a sound of some channels and starts it, from memory or for a packet player.
    void Play()
    {
        s.Check(0xe8863, &GetVoiceRange, 0, s.Out<int>(), s.Out<int>() + 1);
        const int count = s.Draw(3) ? int(1 + s.Draw(2)) : int(1 + s.Draw(kMaxChannels));
        const int first = VoiceCount() > 4 && s.Draw(4) == 0 ? 2 : 0;
        int busy = 0;
        for (int i = 0; i < VoiceCount(); ++i) busy += Voices()[i].state != kVoiceFree;
        if (s.Draw(30) == 0) VoiceGeneration() = 0x7fffff00;
        const int leader = s.Check(0xeb2a1, &AllocateChannels, count, int(s.Draw(4) ? s.Draw(5) * 20 : 101 + s.Draw(3)),
                                   s.Out<int>(), first, int(VoiceCount()));
        if (leader < 0) {
            ++seen.refused;
            return;
        }
        int nowBusy = 0;
        for (int i = 0; i < VoiceCount(); ++i) nowBusy += Voices()[i].state != kVoiceFree;
        seen.stolen += nowBusy < busy + count;

        const bool packets = s.Draw(4) == 0;
        constexpr uint8_t kCodecs[] = {kCodecSigned8,     kCodecSigned16, kCodecXa,      kCodecMicroTalk10,
                                       kCodecMicroTalk5, kCodecLayer3,   kCodecEaLayer3};
        const uint8_t codec = kCodecs[s.Draw(7)];
        const uint8_t group = uint8_t(s.Draw(2) ? 0 : 1 + s.Draw(2));
        seen.groups += group != 0;
        for (int i = 0; i < count; ++i) RandomControls(s, Voices()[Voices()[leader].channels[i]]);
        Voice &voice = Voices()[leader];
        voice.channelCount = uint8_t(count);
        voice.codec = codec;
        voice.sampleRate = uint16_t(s.Between(4000, 48000));
        voice.frameCount = packets ? 0 : 1 + s.Draw(2000);
        voice.tempo = uint16_t(s.Between(0x800, 0x2000));
        voice.group = group;
        voice.groupLeader = uint8_t(group != 0 && s.Draw(2));
        const int player = int(s.Draw(CurrentSettings().options.maxStreams));
        if (packets) PacketPlayers()[player]->voiceId = voice.id;
        s.Check(0xeb68d, &SetDefaultAzimuths, &voice);
        for (int i = 0; i < count; ++i) s.Check(0xe8783, &UpdateLevel, voice.channels[i]);
        s.Check(0xe8e8f, &UpdatePitch, leader);

        for (int i = 0; i < kMaxChannels; ++i) {
            gArena.samplePointers[i] = gArena.samples + s.Draw(0x1000);
            gArena.loopSamples[i] = gArena.samples + s.Draw(0x1000);
            gArena.streamHeaders[i] = s.Draw(3) == 0 ? gArena.samples + s.Draw(0x1000) : nullptr;
            gArena.packetSound.streamHeaders[i] = gArena.streamHeaders[i];
        }
        VoicePlayers()[leader].unidentified84 = s.rng();
        const int lowpass = s.Draw(2) ? s.Between(100, 30000) : 100000;
        const int highpass = s.Draw(2) ? s.Between(100, 10000) : 0;
        if (packets) {
            ++seen.packets;
            const uint16_t tempo = uint16_t(s.Between(0x800, 0x2000));
            s.Check(0xeb213, &StartPacketVoice, player, leader, tempo, lowpass, highpass, &gArena.packetFormat,
                    &gArena.packetSound);
            return;
        }
        ++seen.played;
        const bool loops = s.Draw(2) != 0;
        const int loopStart = loops ? int(s.Draw(voice.frameCount)) : -1;
        const int loopEnd = !loops ? -1 : s.Draw(6) ? s.Between(loopStart, int(voice.frameCount)) : 0;
        if (s.Draw(4)) {
            s.Check(0xe8c46, &StartVoice, leader, loopStart, loopEnd, 0, 0, lowpass, highpass, gArena.samplePointers,
                    gArena.loopSamples, gArena.streamHeaders, 0, uint8_t(s.rng()));
            return;
        }
        // The steps one by one, on a player that StartVoice made ready before.
        VoicePlayer &voicePlayer = VoicePlayers()[leader];
        if (!voicePlayer.stop) voicePlayer.stop = GameAddress<void __cdecl(VoiceChannels *)>(0xecad4);
        StartParams &params = gArena.startParams;
        params.sampleRate = voice.sampleRate;
        params.voice = int16_t(leader);
        params.channelCount = uint8_t(count);
        params.codec = codec;
        params.loopStart = loopStart;
        params.loopEnd = loopEnd;
        params.frameCount = voice.frameCount;
        std::copy_n(gArena.samplePointers, kMaxChannels, params.samples);
        std::copy_n(gArena.loopSamples, kMaxChannels, params.loopSamples);
        std::copy_n(gArena.streamHeaders, kMaxChannels, params.streamHeaders);
        for (int i = 0; i < count; ++i) MixChannels()[voice.channels[i]].nodes = Node<MixNode>(0); // left over
        if (s.Draw(4) == 0) { // what a decoder is given
            const std::vector<uint8_t> rows(reinterpret_cast<uint8_t *>(DecoderInits()),
                                            reinterpret_cast<uint8_t *>(DecoderInits() + kDecoderFamilies));
            for (int family = 0; family < kDecoderFamilies; ++family)
                for (DecoderInit &init : DecoderInits()[family])
                    if (init) init = &LogDecoder;
            s.Check(0xeca02, &PrepareChannels, &voicePlayer.channels, &params);
            std::memcpy(DecoderInits(), rows.data(), rows.size());
        } else {
            s.Check(0xeca02, &PrepareChannels, &voicePlayer.channels, &params);
        }
        s.Check(0xe8bd2, &ApplyPitch, leader);
        for (int i = 0; i < count; ++i) s.Check(0xeb83f, &UpdatePan, voice.channels[i]);
        s.Check(0xec977, &SetLowpass, &voicePlayer.channels, lowpass);
        s.Check(0xec9c5, &SetHighpass, &voicePlayer.channels, highpass);
        s.Check(0xec94a, &SetTempo, &voicePlayer.channels, voice.tempo);
        if (s.Draw(2))
            s.Check(0xecaaa, &StartChannels, &voicePlayer.channels);
        else
            for (int i = 0; i < count; ++i) s.Check(0xec12e, &StartChannel, voice.channels[i]);
    }

    void Stop()
    {
        const int voice = PlayingVoice();
        if (voice < 0) return;
        ++seen.ended;
        switch (s.Draw(4)) {
        case 0: s.Check(0xe8811, &StopVoice, Voices()[voice].id); break;
        case 1: s.Check(0xe8811, &StopVoice, Voices()[voice].id + 0x100); break;
        case 2: s.Check(0xe8b6f, &ReleaseVoice, voice); break;
        default: // a channel whose sound is over; 0xeb551 only frees the voice, so its nodes go first
            s.ctx.Original<void(__cdecl *)(VoiceChannels *)>(0xecad4)(&VoicePlayers()[voice].channels);
            Voices()[voice].state = uint8_t(1 + s.Draw(2));
            Voices()[voice].group = uint8_t(s.Draw(3));
            s.Check(0xeb551, &VoiceFinished, voice);
            break;
        }
    }

    void Service()
    {
        for (int i = int(s.Draw(6)); i >= 0; --i) s.Check(0xe71dc, &ServiceVoices);
    }

    void UseVoice()
    {
        const int leader = PlayingVoice();
        if (leader < 0) return;
        const Voice &sound = Voices()[leader];
        const int voice = sound.channels[s.Draw(sound.channelCount)];
        RandomControls(s, Voices()[voice]);
        s.Check(0xe8783, &UpdateLevel, voice);
        s.Check(0xeb7d7, &ApplyPan, voice);
        s.Check(0xeb121, &ApplySend, voice, int(s.Draw(uint32_t(EffectBusCount()))));
        s.Check(0xe8127, &ApplyGains, voice);
        s.Check(0xeb83f, &UpdatePan, voice);
        s.Check(0xe8e8f, &UpdatePitch, leader);
        s.Check(0xe8bd2, &ApplyPitch, leader);
        s.Check(0xe956b, &AzimuthToGains, uint16_t(s.rng()), s.Out<float>());
    }

    void UseChannels()
    {
        const int leader = PlayingVoice();
        if (leader < 0) return;
        const int channel = Voices()[leader].channels[s.Draw(Voices()[leader].channelCount)];
        VoiceChannels *const channels = &VoicePlayers()[leader].channels;
        s.Check(0xec216, &SetChannelGain, channel, int(s.Draw(OutputCount())), s.Unit());
        s.Check(0xec240, &SetChannelSend, channel, int(s.Draw(uint32_t(EffectBusCount()))), s.Unit());
        s.Check(0xec876, &SetChannelStep, channel, s.Between(1, 0x60000));
        s.Check(0xee683, &SetChannelTempo, channel, s.Between(0x800, 0x2000));
        s.Check(0xee6a4, &SetChannelLowpass, channel, s.Draw(2) ? s.Unit() : 1.0f);
        s.Check(0xee764, &SetChannelHighpass, channel, s.Draw(2) ? s.Between(1, 9000) : 0);
        s.Check(0xec94a, &SetTempo, channels, s.Between(0x800, 0x2000));
        s.Check(0xec977, &SetLowpass, channels, s.Between(100, 40000));
        s.Check(0xec9c5, &SetHighpass, channels, s.Between(-1, 1) * 700);
        const uint8_t *const header = gArena.samples + s.Draw(0x1000);
        s.Check(0xede31, &InitializeStream, Node<StreamNode>(1), header, s.Draw(3) ? channel : -1);
    }

    void LookUp()
    {
        if (!VoiceCount()) return;
        const int voice = AnyVoice(), leader = PlayingVoice();
        constexpr int kIdOffsets[] = {0, 0x100, 1, -0x40000000};
        s.Check(0xeb659, &FindVoice, leader < 0 ? voice : Voices()[leader].id + kIdOffsets[s.Draw(4)]);
        s.Check(0xeb659, &FindVoice, int(s.rng()));
        s.Check(0xeb659, &FindVoice, int(VoiceCount()));
        s.Check(0xeec05, &FindPacketPlayer, voice);
        for (int i = 0; i < kPlayers; ++i)
            if (PacketPlayers()[i] && PacketPlayers()[i]->voiceId >= 0)
                s.Check(0xeec05, &FindPacketPlayer, PacketPlayers()[i]->voiceId & 0xff);
        s.Check(0xeb27d, &IsSelected, voice, int(s.Draw(kMaxChannels + 1)));
        if (leader >= 0) {
            const Voice &sound = Voices()[leader];
            for (int i = 0; i < sound.channelCount; ++i) s.Check(0xeb1ae, &LeadingVoice, sound.channels[i]);
            s.Check(0xe78c4, &HighestChannel, leader, int(s.Draw(sound.channelCount + 1)));
            int *const cursor = s.Out<int>();
            *cursor = -1;
            for (int i = 0; i < 4 && s.Check(0xeb77a, &NextInGroup, leader, cursor); ++i) {}
        }
        s.Check(0xe7912, &CreatePacketPlayer, &LogReleased, nullptr, &gArena.out[1],
                gArena.players[s.Draw(kPlayers)], 0x11cu);
    }

    void UseEffects()
    {
        EffectBus *&bus = gArena.buses[s.Draw(uint32_t(std::size(gArena.buses)))];
        if (!bus) {
            const uint32_t index = s.Draw(uint32_t(EffectBusCount()));
            EffectBus **const out = s.Out<EffectBus *>();
            s.Check(0xe779d, &OpenEffectBus, s.Draw(6) == 0, index, out);
            bus = *out;
            return;
        }
        if (BusEffects()[bus->index]) BusBuffers()[bus->index][s.Draw(8)] = s.Unit();
        switch (s.Draw(12)) {
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
            MakePreset(s, false);
            ++seen.effects;
            if (s.Draw(3) == 0 && bus->idle) {
                bus->effect = s.Check(0xeb0d3, &CreateBusEffect, bus, reinterpret_cast<EffectPreset *>(gArena.preset));
                bus->idle = 0;
            } else {
                s.Check(0xe7895, &EffectBus::SetPreset, bus, gArena.preset);
            }
            break;
        case 5:
        case 6:
        case 7:
        case 8:
            if (bus->idle) break;
            ++seen.levels;
            s.Check(0xe7811, &EffectBus::SetLevel, bus, s.Unit() * 1.6f - 0.3f);
            bus->level[s.Draw(kMaxChannels)] = s.Unit();
            s.Check(0xeb151, &ApplyBusLevel, bus, OutputCount() == 6 ? s.Between(-1, 5) : -1);
            s.Check(0xeaea0, &SetEffectLevel, int(s.Draw(kMaxChannels)), s.Unit(), bus->effect);
            break;
        case 9:
            if (!bus->idle) s.Check(0xe77f9, &EffectBus::Detach, bus);
            break;
        case 10:
            if (bus->idle) break;
            if (s.Draw(2)) {
                s.Check(0xeb0ff, &RemoveBusEffect, bus);
            } else {
                s.Check(0xea6c9, &DestroyEffectNodes, int(bus->index), bus->effect);
                // So that they can be destroyed again: no nodes, and an empty list of ports.
                bus->effect->preset.nodeCounts[bus->effect->layout - 1][3] = 0;
                bus->effect->ports = static_cast<MixNode **>(s.Check(0xea2ce, &HeapAllocate, 0x1c));
                s.Check(0xeadfe, &RemoveEffect, int(bus->index), bus->effect);
                // A bus without effects has no nodes to destroy, whatever the effect says.
                if (!BusActive()[bus->index]) s.Check(0xea6c9, &DestroyEffectNodes, int(bus->index), bus->effect);
            }
            bus->effect = nullptr;
            bus->idle = 1;
            break;
        default:
            if (s.Draw(4) == 0) {
                bus->magic ^= 1; // not a bus any more: left alone
                s.Check(0xe785d, &EffectBus::Destroy, bus);
                bus->magic ^= 1;
            }
            if (s.Draw(2))
                s.Check(0xe78bc, &EffectBus::Close, bus);
            else
                s.Check(0xe785d, &EffectBus::Destroy, bus);
            bus = nullptr;
            break;
        }
    }

    Session &s;
    Witness &seen;
};

DIFF_TEST(EaMixer_Library, 0xe9148)
{
    Session s(ctx, kHeapBytes);
    s.label = "library";
    Witness seen;
    for (const uint32_t seed : fuzz::Seeds(120)) {
        if (!s.Reset(seed)) break;
        ctx.Mark("library");
        Library library(s, seen);
        if (library.Start())
            for (int step = 0; step < 60; ++step) library.Step();
        library.Finish();
    }
    fuzz::RequireOccurred(ctx, "a sound started", seen.played, 500);
    fuzz::RequireOccurred(ctx, "a packet sound started", seen.packets, 100);
    fuzz::RequireOccurred(ctx, "a voice was stolen", seen.stolen, 50);
    fuzz::RequireOccurred(ctx, "a sound found no voices", seen.refused, 50);
    fuzz::RequireOccurred(ctx, "a sound stopped", seen.ended, 100);
    fuzz::RequireOccurred(ctx, "a sound had a group", seen.groups, 100);
    fuzz::RequireOccurred(ctx, "an effect was made", seen.effects, 100);
    fuzz::RequireOccurred(ctx, "an effect's level was set", seen.levels, 100);
    fuzz::RequireOccurred(ctx, "a start failed", seen.failures);
    fuzz::RequireOccurred(ctx, "the device could not be asked what it can do", seen.probeFailures, 3);
}

// Taking, finding and freeing voices, on a table of voices in any state.
DIFF_TEST(EaMixer_VoiceTable, 0xeb2a1)
{
    Session s(ctx);
    s.label = "voice table";
    uint64_t allocated = 0, refused = 0, released = 0;
    for (const uint32_t seed : fuzz::Seeds(500)) {
        if (!s.Reset(seed)) break;
        constexpr int kVoices = 9;
        Initialized() = true;
        VoiceCount() = kVoices;
        CurrentSettings().options.voices = kVoices;
        CurrentSettings().options.stealEqualPriority = uint8_t(s.Draw(2));
        std::memset(gArena.nodes[0], 0, sizeof gArena.nodes[0]); // the voice before the first
        Voices() = Node<Voice>(1);
        VoicePlayers() = Node<VoicePlayer>(2);
        VoiceGeneration() = s.Draw(5) == 0 ? 0x7ffffe00 : int(s.Draw(50) << 8);
        ServiceTick() = s.Draw(100);
        const uint32_t groups = 1 + s.Draw(3);
        for (int i = 0; i < kVoices; ++i) {
            Voice &voice = Voices()[i];
            voice.state = uint8_t(s.Draw(4) == 0 ? kVoiceFree : 1 + s.Draw(2));
            voice.leader = int16_t(i > 0 && s.Draw(3) == 0 && Voices()[i - 1].leader < 0 ? i - 1 : -1);
            voice.id = voice.leader < 0 ? int(s.Draw(50) << 8) | i : -1;
            voice.group = uint8_t(s.Draw(groups));
            voice.groupLeader = uint8_t(s.Draw(3) == 0);
            voice.priority = uint8_t(s.Draw(3) * 10 + (s.Draw(5) == 0 ? 90 : 0));
            voice.startTick = s.Draw(8) == 0 ? 0xffffffff : s.Draw(6);
            for (int16_t &channel : voice.channels) channel = int16_t(s.Draw(kVoices));
            VoicePlayers()[i].stop = &LogStop;
        }
        Voices()[kVoices].id = 0x100 | kVoices; // no voice of the table, though it looks like one
        Voices()[kVoices].state = kVoicePlaying;
        s.Check(0xeb659, &FindVoice, Voices()[kVoices].id);
        Voices()[0].id = -0x100; // never a sound's
        Voices()[0].state = kVoicePlaying;
        s.Check(0xeb659, &FindVoice, Voices()[0].id);
        Voices()[0].id = 0;
        int *const out = s.Out<int>();
        for (int step = 0; step < 6; ++step) {
            const int index = int(s.Draw(kVoices));
            const Voice &voice = Voices()[index];
            switch (s.Draw(4)) {
            case 0:
                (s.Check(0xeb2a1, &AllocateChannels, int(s.Draw(kMaxChannels + 1)),
                         int(s.Draw(4) * 10 + s.Draw(2) * 91), out, int(s.Draw(3)), kVoices - int(s.Draw(3))) < 0
                     ? refused
                     : allocated) += 1;
                break;
            case 1:
                if (voice.state == kVoiceFree) break;
                released += voice.group != 0;
                s.Check(0xeb551, &VoiceFinished, index);
                released -= voice.group != 0;
                break;
            case 2: s.Check(0xe8811, &StopVoice, voice.id); break;
            default:
                s.Check(0xe78c4, &HighestChannel, index, int(s.Draw(kMaxChannels + 1)));
                *out = s.Between(-1, kVoices);
                s.Check(0xeb77a, &NextInGroup, index, out);
                s.Check(0xeb659, &FindVoice, voice.id);
                break;
            }
        }
        VoiceCount() = 0;
        Voices()[0].state = kVoicePlaying;
        s.Check(0xe737d, &SetMasterVolume, int(s.Draw(128)));
    }
    fuzz::RequireOccurred(ctx, "voices were taken", allocated, 200);
    fuzz::RequireOccurred(ctx, "no voices were found", refused, 50);
    fuzz::RequireOccurred(ctx, "a member of a group was freed", released, 100);
}

// An effect that no longer fits is refused, with the bus's buffer already taken.
DIFF_TEST(EaMixer_FullHeap, 0xeac9b)
{
    Session s(ctx, kHeapBytes);
    s.label = "full heap";
    for (const uint32_t seed : fuzz::Seeds(20)) {
        if (!s.Reset(seed)) break;
        EffectBusCount() = 2;
        s.Check(0xeafd0, &ClearMemory, gArena.heap, kHeapBytes);
        s.Check(0xea273, &InitializeHeap, gArena.heap, kHeapBytes);
        s.Check(0xeabd6, &InitializeEffects);
        const Heap &heap = *MixerHeap();
        const HeapBlock &last = heap.blocks[heap.last + 1];
        const int room = heap.limit - last.offset - last.size;
        s.Check(0xea2ce, &HeapAllocate, room - 0x60 - int(s.Draw(2)) * kBlockBytes);
        if (s.Check(0xeac9b, &CreateEffect, 44100, 1, reinterpret_cast<const EffectPreset *>(gArena.preset)))
            ctx.Fail("the effect was made: the heap is not full");
        BusBuffers()[1] = nullptr;
        s.Check(0xeac40, &ShutDownEffects);
        s.Check(0xea2ce, &HeapAllocate, 8); // where the buffers of the buses were
        s.Check(0xeac40, &ShutDownEffects);

        // Ours refuses a bus that doesn't fit (the original crashes: see the narrowing for 0xe779d).
        while (isnd::HeapAllocate(sizeof(EffectBus))) {}
        if (OpenEffectBus(0, 0, gArena.buses) != kStatusNoMemory) ctx.Fail("a bus was opened on a full heap");
    }
}

// The pan tables for each speaker layout.
DIFF_TEST(EaMixer_PanTables, 0xe928e)
{
    Session s(ctx, kHeapBytes);
    s.label = "pan";
    for (int layout = 0; layout < 5; ++layout) {
        s.Reset(uint32_t(layout));
        constexpr uint8_t kChannels[] = {1, 2, 4, 5, 3};
        Options &options = CurrentSettings().options;
        options.channels = kChannels[layout];
        OutputCount() = uint8_t(options.channels == 5 ? 6 : options.channels);
        s.Check(0xeafd0, &ClearMemory, gArena.heap, kHeapBytes);
        s.Check(0xea273, &InitializeHeap, gArena.heap, kHeapBytes);
        CurrentPanMode() = -1;
        for (int i = 0; i < 5; ++i) SpeakerAngles()[i] = float(i + 1);
        s.Check(0xe95d9, &SetUpSpeakers);
        s.SoilHeap();
        if (options.channels == 3) continue; // no angles for three speakers
        s.Check(0xe928e, &BuildPanTables);
        for (int azimuth = 0; azimuth < 0x10000; azimuth += 0x155)
            s.Check(0xe956b, &AzimuthToGains, uint16_t(azimuth), s.Out<float>());
        s.Check(0xe95c3, &FreePanTables);
    }
}

} // namespace ea_mixer_test
