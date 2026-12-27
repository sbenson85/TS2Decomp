#pragma once
// cGZSpeexCodec over libspeex 1.0.3. The inputs are made here (integer arithmetic only, so they are the same everywhere);
// the digests are of what this build's codec makes of them.
#include "harness.h"

#include "audio/cGZSpeexCodec.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace golden::speex {

using Samples = std::vector<int16_t>;
using Bytes = std::vector<uint8_t>;

constexpr uint32_t kFrameSizes[3] = {160, 320, 640};
constexpr uint32_t kRates[3] = {8000, 16000, 32000};
constexpr size_t kHeaderSize = 15;

// A sine by a resonator in fixed point: amplitude 8000, `step` the angle per sample in 2^-15 radians, rising by `sweep`
// every 64 samples.
inline Samples Chirp(uint32_t count, int32_t step, int32_t sweep)
{
    Samples out(count);
    int32_t sine = 0, cosine = 8000 << 8;
    for (uint32_t i = 0; i < count; ++i) {
        const int32_t angle = step + sweep * static_cast<int32_t>(i / 64);
        sine += static_cast<int32_t>(static_cast<int64_t>(cosine) * angle >> 15);
        cosine -= static_cast<int32_t>(static_cast<int64_t>(sine) * angle >> 15);
        out[i] = static_cast<int16_t>(sine >> 8);
    }
    return out;
}

inline Samples Impulses(uint32_t count)
{
    Samples out(count, 0);
    for (uint32_t i = 37; i < count; i += 401) out[i] = (i & 1) ? 16000 : -16000;
    return out;
}

inline cGZSpeexCodec *MakeCodec()
{
    cGZSpeexCodec *const codec = cGZSpeexCodec::Create();
    codec->AddRef();
    return codec;
}

inline Bytes Encode(int32_t mode, const Samples &sound)
{
    std::srand(1); // the library draws noise from rand
    Tape tape;
    cGZSpeexCodec *const codec = MakeCodec();
    codec->StartEncoding(tape.Out(), mode, static_cast<uint32_t>(sound.size() * 2));
    codec->Encode(tape.Out(), sound.data(), static_cast<uint32_t>(sound.size()));
    codec->StopEncoding(tape.Out());
    codec->Release();
    return tape.mBytes;
}

// Decodes `count` samples in calls of `step`. `ok` is whether every call succeeded.
inline Samples Decode(const Bytes &bytes, uint32_t count, uint32_t step, bool *ok = nullptr, uint32_t *got = nullptr)
{
    std::srand(1);
    Tape tape(bytes);
    cGZSpeexCodec *const codec = MakeCodec();
    Samples out(count, 0x5555);
    bool all = codec->StartDecoding(tape.In());
    uint32_t at = 0;
    while (all && at < count) {
        uint32_t n = std::min(step, count - at);
        all = codec->Decode(tape.In(), out.data() + at, &n);
        at += n;
    }
    codec->Release();
    if (ok) *ok = all;
    if (got) *got = at;
    return out;
}

// The signal to noise ratio in dB at the best delay up to `maxDelay`.
inline double Snr(const Samples &in, const Samples &out, uint32_t maxDelay)
{
    double best = -100;
    for (uint32_t delay = 0; delay <= maxDelay; ++delay) {
        double signal = 0, noise = 0;
        for (size_t i = 0; i + delay < out.size() && i < in.size(); ++i) {
            const double a = in[i], d = a - out[i + delay];
            signal += a * a;
            noise += d * d;
        }
        if (noise > 0) best = std::max(best, 10 * std::log10(signal / noise));
    }
    return best;
}

struct Golden {
    uint64_t encoded, decoded;
    uint32_t encodedSize;
    double snrFloor; // dB: well under what was measured
};

inline void RoundTrip(int32_t mode, const Samples &sound, const Golden &golden, uint32_t maxDelay)
{
    const Bytes bytes = Encode(mode, sound);
    Equal("encoded size", bytes.size(), golden.encodedSize);
    Equal("encoded digest", Digest(bytes), golden.encoded);
    const uint32_t frame = kFrameSizes[mode];
    const uint32_t count = (static_cast<uint32_t>(sound.size()) + frame - 1) / frame * frame;
    bool ok = false;
    const Samples out = Decode(bytes, count, 777, &ok);
    Check(ok, "decoding all the frames");
    Equal("decoded digest", Digest(out), golden.decoded);
    if (golden.snrFloor > 0) {
        const double snr = Snr(sound, out, maxDelay);
        if (snr < golden.snrFloor) std::printf("    snr %.2f dB\n", snr);
        Check(snr >= golden.snrFloor, "waveform fidelity");
    }
}

inline void Narrowband()
{
    RoundTrip(cIGZSpeexCodec::kNarrowband, Chirp(8000, 3217, 0), {0x490e81c9b3588498ull, 0x3a5daedae37fe50aull, 1965, 35}, 200);
    RoundTrip(cIGZSpeexCodec::kNarrowband, Chirp(8000, 1500, 40), {0x6eb275fec372b1faull, 0x9bdea60311fe8347ull, 1965, 0}, 0);
    RoundTrip(cIGZSpeexCodec::kNarrowband, Impulses(4001), {0x76a03378386d6d6ull, 0xeb2293fb1a1d8cbull, 1029, 0}, 0);
}
inline void Wideband()
{
    RoundTrip(cIGZSpeexCodec::kWideband, Chirp(16000, 1608, 0), {0x3693bbf21787cb21ull, 0x589340d9c39cb1full, 3565, 40}, 400);
    RoundTrip(cIGZSpeexCodec::kWideband, Chirp(16000, 700, 30), {0xd59e9983cb4aa708ull, 0xb7c1474b842e06d0ull, 3565, 0}, 0);
    RoundTrip(cIGZSpeexCodec::kWideband, Impulses(6001), {0xbb9ead329f0c2e1aull, 0x54449de16662fe13ull, 1364, 0}, 0);
}
inline void UltraWideband()
{
    RoundTrip(cIGZSpeexCodec::kUltraWideband, Chirp(32000, 804, 0), {0xe3d5778d18cd9d43ull, 0x6253bf5d88a14a17ull, 4565, 40}, 800);
    RoundTrip(cIGZSpeexCodec::kUltraWideband, Chirp(32000, 350, 20), {0xe45bf3662f17970ull, 0x6faa096c2eb2986bull, 4565, 0}, 0);
    RoundTrip(cIGZSpeexCodec::kUltraWideband, Impulses(9001), {0xb822f4e306843a42ull, 0x8e7cc12dbfe6ae40ull, 1380, 0}, 0);
}

// The 15 bytes in front of the frames, and what is refused.
inline void Header()
{
    const Samples sound = Chirp(700, 3000, 0);
    for (int32_t mode = 0; mode < 3; ++mode) {
        const Bytes bytes = Encode(mode, sound);
        const uint16_t frame = static_cast<uint16_t>(kFrameSizes[mode]);
        const uint8_t expected[kHeaderSize] = {'S', 'P', 'X', '1', 1, 0x78, 5, 0, 0, static_cast<uint8_t>(mode), 0, 0, 0,
                                               static_cast<uint8_t>(frame), static_cast<uint8_t>(frame >> 8)};
        Check(bytes.size() > kHeaderSize && std::memcmp(bytes.data(), expected, kHeaderSize) == 0, "header bytes");
    }
    const Bytes good = Encode(0, sound);
    for (const size_t offset : {size_t{0}, size_t{4}}) { // the magic, the version
        Bytes bad = good;
        bad[offset] ^= 1;
        Tape tape(bad);
        cGZSpeexCodec *const codec = MakeCodec();
        Check(!codec->StartDecoding(tape.In()), "a damaged header is refused");
        codec->Release();
    }
}

// A stream cut anywhere in its frames gives the whole frames before the cut, then fails.
inline void Truncated()
{
    const Bytes bytes = Encode(1, Chirp(1600, 1608, 0));
    const Samples whole = Decode(bytes, 1600, 320);
    const size_t frameBytes = bytes[kHeaderSize] + 1u;
    Equal("frame bytes", (bytes.size() - kHeaderSize) % frameBytes, 0u);
    for (const size_t size : {kHeaderSize, kHeaderSize + 1, kHeaderSize + frameBytes - 1, kHeaderSize + frameBytes * 2 + 3}) {
        const size_t frames = (size - kHeaderSize) / frameBytes;
        bool ok = true;
        uint32_t got = 0;
        const Samples part = Decode({bytes.begin(), bytes.begin() + size}, 1600, 320, &ok, &got);
        Check(!ok, "a cut stream fails");
        Equal("samples before the cut", got, frames * 320);
        Check(std::memcmp(part.data(), whole.data(), got * 2) == 0, "the samples before the cut are the same");
    }
    Tape tape({bytes.begin(), bytes.begin() + 9});
    cGZSpeexCodec *const codec = MakeCodec();
    Check(!codec->StartDecoding(tape.In()), "a cut header is refused");
    codec->Release();
}

// ORIGINAL-BUG (0xb16e23): a frame the library can't decode plays the one before again.
inline void DamagedReplays()
{
    for (int32_t mode = 0; mode < 3; ++mode) {
        const uint32_t frame = kFrameSizes[mode];
        Bytes bytes = Encode(mode, Chirp(4 * frame, 2000 >> mode, 0));
        size_t at = kHeaderSize + bytes[kHeaderSize] + 1; // the second frame
        bytes[at] = 1;          // one byte: the library's end-of-stream mark (mode 15), which it won't decode
        bytes[at + 1] = 0x78;
        bytes.erase(bytes.begin() + at + 2, bytes.begin() + at + 1 + bytes[kHeaderSize]);
        bool ok = false;
        const Samples out = Decode(bytes, 2 * frame, frame, &ok);
        Check(ok, "the damaged frame still counts");
        size_t differ = 0;
        while (differ < frame && out[differ] == out[frame + differ]) ++differ;
        if (differ < frame) std::printf("    mode %d: sample %zu: %d then %d\n", mode, differ, out[differ], out[frame + differ]);
        Check(differ == frame, "the damaged frame repeats the first");
    }
}

// A header with a smaller frame than the mode's (ours clamps: the decoder never writes past its buffer).
inline void SmallFrame()
{
    for (int32_t mode = 0; mode < 3; ++mode) {
        const uint32_t frame = kFrameSizes[mode], little = 100;
        Bytes bytes = Encode(mode, Chirp(3 * frame, 2000 >> mode, 0));
        const Samples whole = Decode(bytes, 3 * frame, frame);
        bytes[13] = little;
        bytes[14] = 0;
        bool ok = false;
        const Samples cut = Decode(bytes, 3 * little, little, &ok);
        Check(ok, "decoding with a small frame");
        for (uint32_t i = 0; i < 3; ++i)
            Check(std::memcmp(&whole[i * frame], &cut[i * little], little * 2) == 0, "the frame's first samples");
    }
}

// An encoder and a decoder in one codec, ended in every order and by deleting.
inline void Lifecycle()
{
    const Samples sound = Chirp(640, 1608, 0);
    const Bytes encoded = Encode(1, sound);
    enum End { kDeleted, kEncoderFirst, kDecoderFirst, kBothStopped, kEnds };
    for (int end = 0; end < kEnds; ++end)
        for (int decoderFirst = 0; decoderFirst < 2; ++decoderFirst) {
            std::srand(1);
            Tape in(encoded), out;
            cGZSpeexCodec *const codec = MakeCodec();
            if (decoderFirst) Check(codec->StartDecoding(in.In()), "decoder start");
            Check(codec->StartEncoding(out.Out(), 1, 1280), "encoder start");
            if (!decoderFirst) Check(codec->StartDecoding(in.In()), "decoder start");
            Check(!codec->StartEncoding(out.Out(), 0, 4), "one encoding at a time");
            Check(codec->StartDecoding(in.In()), "starting a started decoder reads nothing");
            if (end == kEncoderFirst || end == kBothStopped) Check(codec->StopEncoding(out.Out()), "encoder stop");
            if (end == kDecoderFirst || end == kBothStopped) {
                Check(codec->StopDecoding() && codec->StopDecoding(), "decoder stop, twice");
                uint32_t n = 10;
                int16_t samples[10];
                Check(!codec->Decode(in.In(), samples, &n) && n == 0, "nothing after stop");
            }
            if (end == kEncoderFirst) {
                uint32_t n = 320;
                Samples samples(320);
                Check(codec->Decode(in.In(), samples.data(), &n) && n == 320, "decoding goes on");
            }
            if (end == kDecoderFirst) Check(codec->Encode(out.Out(), sound.data(), 320), "encoding goes on");
            if (end == kBothStopped) Check(!codec->Encode(out.Out(), sound.data(), 1), "no encoding after stop");
            codec->Release();
        }
}

// The codec as a data source over a record.
inline void DataSource()
{
    const Bytes bytes = Encode(2, Chirp(2000, 804, 0));
    std::srand(1);
    Tape tape(bytes);
    cGZSpeexCodec *const codec = MakeCodec();
    gzsnd::cIGZSndDataSource *const source = codec;
    Check(!source->Open(), "no record yet");
    source->SetStream(&tape);
    Check(source->IsSupported() && source->IsOpen(), "supported and open");
    Equal("data size", source->GetDataSize(), 4000u);
    const gzsnd::SndDataFormat &format = *source->GetFormat();
    Equal("channels", format.mChannels, 1u);
    Equal("sample rate", format.mSamplesPerSecond, kRates[2]);
    Equal("bytes per second (ORIGINAL-BUG: bits)", format.mBytesPerSecond, kRates[2] * 16);
    Bytes first(5000), second(5000);
    Equal("read", source->Read(first.data(), 2560), 2560u);
    Check(source->Rewind(), "rewind");
    std::srand(1);
    Equal("read again", source->Read(second.data(), 2560), 2560u);
    Check(std::memcmp(first.data(), second.data(), 2560) == 0, "the same after a rewind");
    Check(source->Close() && !source->IsOpen(), "close");
    Equal("data size closed", source->GetDataSize(), 0u);
    Equal("read closed", source->Read(first.data(), 100), 0u);
    Equal("record closed", tape.mClosed, 1);
    source->SetStream(nullptr);
    codec->Release();
}

inline void RunAll()
{
    Run("speex.narrowband_8k", Narrowband);
    Run("speex.wideband_16k", Wideband);
    Run("speex.ultrawideband_32k", UltraWideband);
    Run("speex.header", Header);
    Run("speex.truncated_stream", Truncated);
    Run("speex.damaged_frame_replays", DamagedReplays);
    Run("speex.small_frame_header_clamp", SmallFrame);
    Run("speex.encoder_decoder_teardown", Lifecycle);
    Run("speex.data_source", DataSource);
}

} // namespace golden::speex
