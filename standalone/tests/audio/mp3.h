#pragma once
// CMpegBase (over minimp3) and cHitMp3DecoderDataSource, on MPEG-1 layer III frames written here bit by bit: mono, 44.1
// kHz, 128 kbit/s, spectral lines of -1, 0 and +1 in the count1 region (table B), no bit reservoir. No recorded audio.
#include "harness.h"

#include "audio/CMpegBase.h"
#include "audio/cHitMp3DecoderDataSource.h"

#include <algorithm>
#include <cstdlib>
#include <memory>

namespace golden::mp3 {

using Bytes = std::vector<uint8_t>;

constexpr uint32_t kHeader = 0xfffb90c0;
constexpr size_t kFrameBytes = 417, kSamples = 1152;

struct Bits {
    Bytes &bytes;
    size_t at; // in bits, from the start of `bytes`
    void Put(uint32_t value, uint32_t count)
    {
        for (uint32_t i = count; i-- != 0; ++at)
            if (value >> i & 1) bytes[at / 8] |= static_cast<uint8_t>(0x80 >> (at % 8));
    }
};

inline Bytes HeaderBytes(uint32_t header)
{
    return {static_cast<uint8_t>(header >> 24), static_cast<uint8_t>(header >> 16), static_cast<uint8_t>(header >> 8),
            static_cast<uint8_t>(header)};
}

// `quads` groups of four lines in each granule; none makes a silent frame.
inline Bytes Frame(uint32_t quads, uint32_t seed, uint32_t mainDataBegin = 0, uint32_t header = kHeader)
{
    Bytes frame = HeaderBytes(header);
    frame.resize(kFrameBytes, 0);
    Bits side{frame, 32};
    side.Put(mainDataBegin, 9);
    side.Put(0, 5 + 4); // private, scfsi
    uint32_t lengths[2] = {};
    for (uint32_t granule = 0; granule < 2; ++granule)
        for (uint32_t q = 0; q < quads; ++q) {
            const uint32_t values = (seed + granule * 7 + q * 5) % 15 + 1;
            lengths[granule] += 4;
            for (uint32_t bit = 0; bit < 4; ++bit) lengths[granule] += values >> bit & 1;
        }
    for (uint32_t granule = 0; granule < 2; ++granule) {
        side.Put(lengths[granule], 12);
        side.Put(0, 9);       // big_values
        side.Put(170, 8);     // global_gain
        side.Put(0, 4 + 1);   // scalefac_compress, no window switching
        side.Put(0, 15 + 4 + 3); // table_select, region counts
        side.Put(0, 1 + 1);   // preflag, scalefac_scale
        side.Put(1, 1);       // count1 table B
    }
    Bits data{frame, (4 + 17) * 8};
    for (uint32_t granule = 0; granule < 2; ++granule)
        for (uint32_t q = 0; q < quads; ++q) {
            const uint32_t values = (seed + granule * 7 + q * 5) % 15 + 1;
            data.Put(~values & 15, 4);
            for (uint32_t bit = 4; bit-- != 0;)
                if (values >> bit & 1) data.Put((seed + q + bit) / 3 & 1, 1);
        }
    return frame;
}

inline Bytes Stream(uint32_t frames, uint32_t quads)
{
    Bytes stream;
    for (uint32_t i = 0; i < frames; ++i) {
        const Bytes frame = Frame(quads, i + 1);
        stream.insert(stream.end(), frame.begin(), frame.end());
    }
    return stream;
}

inline void Headers()
{
    struct Case {
        uint32_t header;
        bool ok;
        uint32_t layer, channels, size;
    };
    constexpr Case kCases[] = {
        {0xfffb90c0, true, 3, 1, 413},  // MPEG-1 III 128k mono
        {0xfffb9000, true, 3, 2, 413},  // stereo
        {0xfffb9204, true, 3, 2, 414},  // padded
        {0xfffd90c0, true, 2, 1, 518},  // layer II, 160k
        {0xfff380c0, true, 3, 1, 204},  // MPEG-2 III, 64k at 22.05 kHz
        {0xfffbe4c0, true, 3, 1, 956},  // 320k at 48 kHz
        {0xffff90c0, false, 1, 1, 0},   // layer I never plays
        {0xfffb00c0, false, 3, 1, 0},   // free bit rate
        {0xfffbf0c0, false, 0, 0, 0},   // reserved bit rate
        {0xfffb9cc0, false, 0, 0, 0},   // reserved sample rate
        {0xfff990c0, false, 0, 0, 0},   // reserved layer
        {0xffe390c0, false, 0, 0, 0},   // MPEG-2.5: not a sync for this class
        {0x49443303, false, 0, 0, 0},   // "ID3"
    };
    for (const Case &c : kCases) {
        auto mpeg = std::make_unique<CMpegBase>();
        Equal("accepted", mpeg->ReadHeader(c.header), c.ok);
        if (c.ok) {
            Equal("layer", mpeg->mLayer, c.layer);
            Equal("channels", mpeg->mChannels, c.channels);
            Equal("frame size", mpeg->mFrameSize, c.size);
        }
    }
}

struct Decoded {
    std::vector<int16_t> samples;
    uint32_t failed = 0;
};
inline Decoded DecodeFrames(const Bytes &stream, uint32_t frames)
{
    auto mpeg = std::make_unique<CMpegBase>();
    mpeg->Start(stream.data(), 0);
    Decoded out;
    for (uint32_t i = 0; i < frames; ++i) {
        std::vector<int16_t> frame(kSamples, 0x5555);
        if (!mpeg->DecodeFrame(frame.data())) ++out.failed;
        out.samples.insert(out.samples.end(), frame.begin(), frame.end());
    }
    Equal("position", mpeg->mInputBit, frames * kFrameBytes * 8);
    Equal("samples size", mpeg->mSamplesSize, kSamples * 2);
    return out;
}

inline void Silence()
{
    const Decoded out = DecodeFrames(Stream(4, 0), 4);
    Equal("failed frames", out.failed, 0u);
    Equal("digest of silence", Digest(out.samples), Digest(std::vector<int16_t>(4 * kSamples)));
}

inline void Tone()
{
    const Decoded out = DecodeFrames(Stream(6, 24), 6);
    Equal("failed frames", out.failed, 0u);
    int peak = 0;
    for (const int16_t sample : out.samples) peak = std::max(peak, std::abs(static_cast<int>(sample)));
    Check(peak > 100, "the frames are not silent");
    Equal("PCM digest", Digest(out.samples), 0x8dc07b3eccac418cull);
}

inline void Malformed()
{
    // A frame that begins in bytes never given is damaged.
    Bytes stream = Frame(24, 1, 200);
    auto mpeg = std::make_unique<CMpegBase>();
    mpeg->Start(stream.data(), 0);
    std::vector<int16_t> samples(kSamples, 0x5555);
    Check(!mpeg->DecodeFrame(samples.data()), "a missing bit reservoir fails");
    Check(std::all_of(samples.begin(), samples.end(), [](int16_t s) { return s == 0; }), "and leaves silence");

    // A frame of layer II is silence, one with a bad sync is refused and left where it is.
    Bytes layer2 = Frame(0, 1, 0, 0xfffd90c0);
    layer2.resize(4 + 518);
    mpeg->Start(layer2.data(), 0);
    std::fill(samples.begin(), samples.end(), static_cast<int16_t>(0x5555));
    Check(mpeg->DecodeFrame(samples.data()), "layer II decodes");
    Check(std::all_of(samples.begin(), samples.end(), [](int16_t s) { return s == 0; }), "layer II is silence");
    Bytes bad = Frame(24, 1);
    bad[0] = 0;
    mpeg->Start(bad.data(), 0);
    Check(!mpeg->DecodeFrame(samples.data()), "a bad sync fails");
    Equal("position", mpeg->mInputBit, 0u);
}

inline void TagAndFrameInfo()
{
    const uint8_t tag[10] = {'I', 'D', '3', 3, 0, 0, 0, 0, 2, 1};
    Equal("tag size", cHitMp3DecoderDataSource::GetTagSize(tag), 2 * 128 + 1 + 10);
    const uint8_t none[10] = {'T', 'A', 'G'};
    Equal("no tag", cHitMp3DecoderDataSource::GetTagSize(none), 0);
    cHitMp3DecoderDataSource::FrameInfo info;
    Check(cHitMp3DecoderDataSource::ReadFrameHeader(HeaderBytes(kHeader).data(), &info), "header");
    Equal("layer", info.mLayer, 3u);
    Equal("size", info.mSize, static_cast<int>(kFrameBytes));
    Equal("samples", info.mSamples, static_cast<int>(kSamples));
    Equal("channels", info.mChannels, 1u);
    Equal("rate", info.mSamplesPerSecond, 44100);
    Equal("bit rate", info.mBitRate, 128);
    Check(cHitMp3DecoderDataSource::ReadFrameHeader(HeaderBytes(0xffe390c0).data(), &info), "MPEG-2.5 header");
    Equal("MPEG-2.5 rate", info.mSamplesPerSecond, 11025);
    Equal("MPEG-2.5 samples", info.mSamples, 576);
    Check(!cHitMp3DecoderDataSource::ReadFrameHeader(HeaderBytes(0xfffbf0c0).data(), &info) && info.mSize == 0,
          "a refused header is zeroed");
}

inline void DataSource()
{
    // An ID3 tag of 20 bytes, a byte of junk, then 12 frames.
    Bytes bytes = {'I', 'D', '3', 3, 0, 0, 0, 0, 0, 10};
    bytes.resize(20, 0);
    bytes.push_back(0x55);
    const Bytes stream = Stream(12, 24);
    bytes.insert(bytes.end(), stream.begin(), stream.end());

    Tape tape(bytes);
    cHitMp3DecoderDataSource *const source = cHitMp3DecoderDataSource::Create();
    source->AddRef();
    source->SetStream(&tape);
    Check(source->Open(), "opens");
    const gzsnd::SndDataFormat &format = *source->GetFormat();
    Equal("channels", format.mChannels, 1u);
    Equal("sample rate", format.mSamplesPerSecond, 44100u);
    Equal("bytes per second", format.mBytesPerSecond, 88200u);
    Equal("data size estimate", source->GetDataSize(), 27051u);
    Check(source->Rewind(), "rewind");

    std::vector<int16_t> pcm;
    for (const uint32_t ask : {100u, 4096u, 1u << 20}) {
        std::vector<int16_t> part(ask / 2);
        const uint32_t got = source->Read(part.data(), ask);
        part.resize(got / 2);
        pcm.insert(pcm.end(), part.begin(), part.end());
    }
    // All 12 frames: Open's own read used up the decoder's delay, which a rewind does not bring back.
    Equal("samples read", pcm.size(), 12 * kSamples);
    Equal("PCM digest", Digest(pcm), 0xf1dc1376ae55c0faull);
    source->Close();
    Equal("record closed", tape.mClosed, 1);
    Check(!source->IsOpen(), "closed");
    source->Release();
}

// ORIGINAL-BUG (0xb38591): a sound shorter than 4096 bytes isn't recognized.
inline void ShortSound()
{
    Tape tape(Stream(9, 24));
    cHitMp3DecoderDataSource *const source = cHitMp3DecoderDataSource::Create();
    source->AddRef();
    source->SetStream(&tape);
    Check(!source->IsSupported(), "a short sound is not supported");
    source->Release();
}

inline void RunAll()
{
    Run("mp3.header_parsing", Headers);
    Run("mp3.silent_frames", Silence);
    Run("mp3.tone_frames_pcm", Tone);
    Run("mp3.malformed_frames", Malformed);
    Run("mp3.tag_and_frame_info", TagAndFrameInfo);
    Run("mp3.data_source", DataSource);
    Run("mp3.short_sound", ShortSound);
}

} // namespace golden::mp3
