// EA's XA and MicroTalk decoders, the PCM and XA source nodes: exact samples where the input makes them known, digests
// of the rest.
#include "harness.h"
#include "rig.h"

#include <cmath>

namespace golden {
namespace {

using namespace isnd;

using Bytes = std::vector<uint8_t>;

// ---- XA blocks ----

void AppendBlock(Bytes &to, int predictor, int shift, const Bytes &codes)
{
    to.push_back(uint8_t(predictor << 4 | shift));
    to.insert(to.end(), codes.begin(), codes.end());
}

// Blocks of noise, going through the four predictors.
Bytes NoiseBlocks(uint32_t seed, int count)
{
    Bytes data;
    for (int i = 0; i < count; ++i) AppendBlock(data, i % 4, 4 + i % 3, Noise(seed + i, 14));
    return data;
}

// Decodes so many frames, in pieces of the given size.
std::vector<float> DecodeXa(const Bytes &data, int frames, int piece, XaDecoder &decoder)
{
    std::vector<float> buffer(size_t(frames) + 2 + kXaBlockFrames);
    float *out = buffer.data() + 2;
    decoder.Start(data.data(), uint32_t(frames) * 4, frames);
    while (decoder.Decode(&out, piece) > 0) {}
    return {buffer.begin() + 2, buffer.begin() + 2 + frames};
}

void XaNibbles(Test &t)
{
    Bytes data;
    AppendBlock(data, 0, 0, {0x17, 0x8f, 0x00, 0x2e, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x90});
    DecoderCpuFeatures() = 0;
    XaDecoder decoder;
    const std::vector<float> out = DecodeXa(data, 28, 28, decoder);
    // Without prediction a sample is its code in the top four bits of 16.
    const int expected[8] = {0x1000, 0x7000, -0x8000, -0x1000, 0, 0, 0x2000, -0x2000};
    for (int i = 0; i < 8; ++i) t.Eq("sample", int(out[i]), expected[i]);
    t.Eq("second last", int(out[26]), -0x7000);
    t.Eq("last", int(out[27]), 0);
}

void XaShift(Test &t)
{
    Bytes data;
    AppendBlock(data, 0, 4, Bytes(14, 0x78));
    AppendBlock(data, 0, 13, Bytes(14, 0x77)); // past 12 a correction is nothing
    XaDecoder decoder;
    const std::vector<float> out = DecodeXa(data, 56, 56, decoder);
    t.Eq("shifted up code", int(out[0]), 0x700);
    t.Eq("shifted down code", int(out[1]), -0x800);
    for (int i = 28; i < 56; ++i) t.Eq("silenced", Bits(out[i]), 0u);
}

void XaPredictorsScalar(Test &t)
{
    const Bytes data = NoiseBlocks(11, 8);
    DecoderCpuFeatures() = 0;
    XaDecoder decoder;
    const std::vector<float> out = DecodeXa(data, 8 * 28, 8 * 28, decoder);
    // The second block predicts with 0.9375 of the sample before.
    const int code = int16_t((data[16] >> 4) << 12) >> (data[15] & 0xf);
    t.Eq("prediction", Bits(out[28]), Bits(float(double(out[27]) * 0.9375f + float(code))));
    t.Eq("digest", Digest(out), 0x1b3576d116fa9c6full);
    const XaDecoder::History history = decoder.GetHistory();
    t.Eq("last", Bits(history.last), Bits(out[223]));
    t.Eq("before last", Bits(history.beforeLast), Bits(out[222]));
}

void XaSse(Test &t)
{
    const Bytes data = NoiseBlocks(11, 8);
    DecoderCpuFeatures() = 0;
    XaDecoder scalar;
    const std::vector<float> plain = DecodeXa(data, 224, 224, scalar);
    DecoderCpuFeatures() = kCpuSse;
    XaDecoder sse;
    const std::vector<float> fast = DecodeXa(data, 224, 224, sse);
    DecoderCpuFeatures() = 0;
    float worst = 0;
    for (int i = 0; i < 224; ++i) worst = std::max(worst, std::fabs(plain[i] - fast[i]));
    t.True("the two round nearly alike", worst < 1.0f);
    t.Eq("digest", Digest(fast), 0x657e0d7ec2fb1a9cull);
    t.Eq("history", Bits(sse.GetHistory().last), Bits(fast[223]));
}

void XaRawBlock(Test &t)
{
    Bytes data = {0xee, 0x01, 0x02, 0xff, 0xfe}; // the two samples to go on from: 258 and -2
    for (int i = 0; i < 28; ++i) {
        const int16_t sample = int16_t(i * 1000 - 14000);
        data.push_back(uint8_t(sample >> 8));
        data.push_back(uint8_t(sample));
    }
    AppendBlock(data, 1, 12, Bytes(14, 0));
    for (const int features : {0, int(kCpuSse)}) {
        DecoderCpuFeatures() = uint32_t(features);
        XaDecoder decoder;
        const std::vector<float> out = DecodeXa(data, 56, 56, decoder);
        for (int i = 0; i < 26; ++i) t.Eq("raw sample", int(out[i]), i * 1000 - 14000);
        // The plain decoder puts the history in front of the next block, over the last two raw samples (ORIGINAL-BUG).
        t.Eq("last but one", int(out[26]), features ? 12000 : -2);
        t.Eq("last", int(out[27]), features ? 13000 : 258);
        t.Eq("predicted from the history given", Bits(out[28]), Bits(258.0f * 0.9375f));
    }
    DecoderCpuFeatures() = 0;
}

void XaPieces(Test &t)
{
    const Bytes data = NoiseBlocks(5, 3);
    XaDecoder whole;
    const std::vector<float> expected = DecodeXa(data, 70, 70, whole);
    for (const int piece : {1, 5, 27, 28, 29, 33}) {
        XaDecoder decoder;
        t.Eq("same in pieces", Digest(DecodeXa(data, 70, piece, decoder)), Digest(expected));
    }
    XaDecoder decoder;
    std::vector<float> buffer(120);
    float *out = buffer.data() + 2;
    t.Eq("start", decoder.Start(data.data(), 280, 70), 0);
    t.Eq("busy", decoder.Start(data.data(), 280, 70), -1);
    t.Eq("clipped to what there is", decoder.Decode(&out, 100), 70);
    t.Eq("advanced", out - (buffer.data() + 2), 70);
    t.Eq("used up", decoder.Decode(&out, 1), 0);
    t.Eq("no data", decoder.Start(nullptr, 4, 1), -1);
}

void XaHistory(Test &t)
{
    Bytes data;
    AppendBlock(data, 2, 12, Bytes(14, 0));
    XaDecoder decoder;
    const XaDecoder::History history = {1000.0f, 500.0f};
    decoder.SetHistory(&history);
    const std::vector<float> out = DecodeXa(data, 28, 28, decoder);
    const float first = float(1000.0 * 1.796875 + 500.0 * -0.8125);
    t.Eq("first", Bits(out[0]), Bits(first));
    t.Eq("second", Bits(out[1]), Bits(float(double(first) * 1.796875 + 1000.0 * -0.8125)));
}

void PcmNodes(Test &t)
{
    Rig rig;
    const std::vector<int16_t> samples = Tone(1, 40);
    DecoderParams params{};
    params.samples = reinterpret_cast<const uint8_t *>(samples.data());
    params.frameCount = 40;
    params.is16Bit = 1;
    PcmOnceNode node{};
    InitializePcmOnce(&node, &params);
    std::vector<float> out(64, -1.0f);
    t.Eq("once", node.process(&node, 32, nullptr, out.data(), 0), 1);
    for (int i = 0; i < 32; ++i) t.Eq("sample", int(out[i]), samples[i]);
    t.Eq("position", params.getPosition(&node), 32);
    t.Eq("end", node.process(&node, 32, nullptr, out.data(), 0), 1);
    t.Eq("tail", int(out[7]), samples[39]);
    for (int i = 8; i < 32; ++i) t.Eq("silence", Bits(out[i]), 0u);
    t.Eq("over", node.process(&node, 32, nullptr, out.data(), 0), -1);

    params.loopStart = 4;
    params.loopEnd = 9;
    PcmLoopNode loop{};
    InitializePcmLoop(&loop, &params);
    t.Eq("loop", loop.process(&loop, 40, nullptr, out.data(), 0), 1);
    for (int i = 0; i < 40; ++i) t.Eq("looped", int(out[i]), samples[i < 10 ? i : 4 + (i - 4) % 6]);

    const uint8_t bytes[4] = {0x00, 0x7f, 0x80, 0xff};
    params.samples = bytes;
    params.frameCount = 4;
    params.is16Bit = 0;
    PcmOnceNode narrow{};
    InitializePcmOnce(&narrow, &params);
    narrow.process(&narrow, 4, nullptr, out.data(), 0);
    const int expected[4] = {0, 127 * 256, -128 * 256, -256};
    for (int i = 0; i < 4; ++i) t.Eq("8 bit", int(out[i]), expected[i]);
}

// A decoder node's samples over several calls.
std::vector<float> Pull(MixNode &node, int calls, int frames, std::vector<int> &results)
{
    std::vector<float> all, out(size_t(frames) + 2 + kXaBlockFrames);
    for (int i = 0; i < calls; ++i) {
        std::fill(out.begin(), out.end(), -7.0f);
        results.push_back(node.process(&node, frames, nullptr, out.data() + 2, 0));
        all.insert(all.end(), out.begin() + 2, out.begin() + 2 + frames);
    }
    return all;
}

void XaOnce(Test &t)
{
    Rig rig;
    const Bytes data = NoiseBlocks(21, 3);
    XaDecoder reference;
    const std::vector<float> expected = DecodeXa(data, 70, 70, reference);
    DecoderParams params{};
    params.samples = data.data();
    params.frameCount = 70;
    XaOnceNode node{};
    InitializeXaOnce(&node, &params);
    std::vector<int> results;
    const std::vector<float> out = Pull(node, 3, 48, results);
    t.Eq("first", results[0], 48);
    t.Eq("padded", results[1], 48);
    t.Eq("over", results[2], -1);
    t.Eq("same samples", Digest(out.data(), 70 * 4), Digest(expected));
    for (int i = 70; i < 96; ++i) t.Eq("silence", Bits(out[i]), 0u);
    t.Eq("position", params.getPosition(&node), 70);
    node.destroy(&node);
}

void XaLoop(Test &t)
{
    Rig rig;
    const Bytes start = NoiseBlocks(31, 1), loop = NoiseBlocks(41, 2);
    DecoderParams params{};
    params.samples = start.data();
    params.loopSamples = loop.data();
    params.loopStart = 28;
    params.loopEnd = 28 + 40 - 1;
    params.codecRevision = 2;
    XaLoopNode node{};
    InitializeXaLoop(&node, &params);
    std::vector<int> results;
    const std::vector<float> out = Pull(node, 4, 32, results);
    for (const int made : results) t.Eq("endless", made, 32);
    t.Eq("digest", Digest(out), 0x7bb422b6bdc63b6dull);
    // 28 before the loop, then 40 frames a turn: 128 - 28 = 2 turns and 20 frames.
    t.Eq("position", params.getPosition(&node), 48);
    node.destroy(&node);
}

void XaLoopInPlace(Test &t)
{
    Rig rig;
    const Bytes data = NoiseBlocks(51, 3);
    XaDecoder reference;
    const std::vector<float> straight = DecodeXa(data, 84, 84, reference);
    DecoderParams params{};
    params.samples = data.data();
    params.loopStart = 35;
    params.loopEnd = 69;
    params.codecRevision = 1;
    XaLoopNode node{};
    InitializeXaLoop(&node, &params);
    std::vector<int> results;
    const std::vector<float> out = Pull(node, 6, 32, results);
    for (const int made : results) t.Eq("endless", made, 32);
    // The first time through, the decoder goes on from the sound's start into the loop.
    t.Eq("start as in one run", Digest(out.data(), 28 * 4), Digest(straight.data(), 28 * 4));
    t.Eq("digest", Digest(out), 0x25bede20d70c5360ull);
    node.destroy(&node);
}

// ---- MicroTalk ----

// Bits from the lowest one of each byte up, as MicroTalkStream::BitReader reads them.
struct LowBitWriter {
    Bytes data;
    int used = 0;
    void Put(uint32_t value, int length)
    {
        for (int i = 0; i < length; ++i, ++used) {
            if (used % 8 == 0) data.push_back(0);
            data.back() |= uint8_t((value >> i & 1) << (used % 8));
        }
    }
    MicroTalkStream::BitReader Reader()
    {
        data.resize(data.size() + 64);
        MicroTalkStream::BitReader reader{data.data() + 1, data[0], 8};
        return reader;
    }
};

void MicroTalkBits(Test &t)
{
    LowBitWriter writer;
    writer.Put(0x5, 3);
    writer.Put(0xab, 8);
    writer.Put(0x1234, 16 - 4);
    writer.Put(0x2a, 6);
    MicroTalkStream::BitReader reader = writer.Reader();
    t.Eq("three", reader.Read(3), 5);
    t.Eq("across bytes", reader.Read(8), 0xab);
    t.Eq("twelve", reader.Read(8), 0x34);
    reader.Skip(4);
    t.Eq("after skip", reader.Read(6), 0x2a);
}

void MicroTalkNoise(Test &t)
{
    LowBitWriter writer;
    writer.Put(0, 1);    // nothing
    writer.Put(0x3, 2);  // +2
    writer.Put(0x1, 2);  // -2
    for (int i = 3; i < 108; ++i) writer.Put(0, 1);
    MicroTalkStream::BitReader reader = writer.Reader();
    float out[108];
    ReadExcitation(&reader, false, out, 1);
    t.Eq("zero", int(out[0]), 0);
    t.Eq("plus", int(out[1]), 2);
    t.Eq("minus", int(out[2]), -2);
    for (int i = 3; i < 108; ++i) t.Eq("rest", Bits(out[i]), 0u);
}

void MicroTalkPulses(Test &t)
{
    LowBitWriter writer;
    writer.Put(0x01, 2); // +1, quiet table next
    writer.Put(0x0b, 4); // +2, loud table next
    writer.Put(0x02, 3); // -1 (loud), quiet next
    writer.Put(0x7f, 8); // a large pulse
    writer.Put(0x1, 1);  // one more than 7
    writer.Put(0x1, 1);  // two more
    writer.Put(0x0, 1);  // end of ones
    writer.Put(0x0, 1);  // negative
    writer.Put(0x7f, 7); // a run of zeros in the loud table
    writer.Put(63, 6);   // as long as there is room
    MicroTalkStream::BitReader reader = writer.Reader();
    float out[108];
    std::fill(std::begin(out), std::end(out), 99.0f);
    ReadExcitation(&reader, true, out, 2);
    const int expected[4] = {1, 2, -1, -9};
    for (int i = 0; i < 4; ++i) t.Eq("pulse", int(out[2 * i]), expected[i]);
    for (int i = 4; i < 54; ++i) t.Eq("run", Bits(out[2 * i]), 0u);
    t.Eq("skipped places untouched", int(out[1]), 99);
}

void MicroTalkPrediction(Test &t)
{
    float reflection[12] = {}, prediction[12];
    ReflectionToPrediction(reflection, prediction);
    for (const float value : prediction) t.True("no reflection, no prediction", value == 0.0f);
    reflection[0] = 0.5f;
    ReflectionToPrediction(reflection, prediction);
    t.Eq("first", Bits(prediction[0]), Bits(-0.5f));
    for (int i = 1; i < 12; ++i) reflection[i] = (i % 2 ? -0.25f : 0.125f);
    ReflectionToPrediction(reflection, prediction);
    t.Eq("digest", Digest(prediction, sizeof prediction), 0x50d75e638b3fa1aeull);
}

// A decoder that reads its settings at the start of the data.
void Fresh(MicroTalkStream &decoder, bool rawSamples)
{
    MicroTalkStream::Carry carry = decoder.GetCarry();
    carry.readsHeader = 1;
    decoder.SetCarry(&carry);
    decoder.SetHasRawSamples(rawSamples);
}

std::vector<float> DecodeMicroTalk(const Bytes &data, int frames, int piece)
{
    CopyFn const before = DecoderCopy();
    DecoderCopy() = &CopyBytes;
    MicroTalkStream decoder;
    Fresh(decoder, false);
    decoder.Start(data.data(), uint32_t(frames) * 4, frames);
    std::vector<float> out(frames);
    float *to = out.data();
    while (decoder.Decode(&to, piece) > 0) {}
    DecoderCopy() = before;
    return out;
}

void MicroTalkFrames(Test &t)
{
    const Bytes data = Noise(7, 4096);
    const std::vector<float> out = DecodeMicroTalk(data, 3 * 432, 3 * 432);
    t.True("something came out", std::any_of(out.begin(), out.end(), [](float v) { return v != 0.0f; }));
    t.Eq("digest", Digest(out), 0xd044b2f2252c163cull);
    for (const int piece : {1, 100, 431, 432, 433})
        t.Eq("same in pieces", Digest(DecodeMicroTalk(data, 3 * 432, piece)), Digest(out));
}

void MicroTalkHalfRate(Test &t)
{
    Bytes data = Noise(9, 4096);
    data[0] |= 1; // the settings' first bit: every second pulse only
    const std::vector<float> out = DecodeMicroTalk(data, 2 * 432, 2 * 432);
    t.Eq("digest", Digest(out), 0xa6f73c82ea85b2c1ull);
}

void MicroTalkRawSamples(Test &t)
{
    // All zeros code silence: 15 bits of settings, 64 of coefficients, then 4 subframes of 18 and 108 two-bit pulses,
    // so the next byte of which no bit is read is the 127th after the marker.
    Bytes data(512);
    data[0] = 0xee;
    const uint8_t raw[10] = {0, 10, 0, 3, 0x03, 0xe8, 0xf8, 0x30, 0x0b, 0xb8}; // at 10, 3 samples
    std::copy(std::begin(raw), std::end(raw), data.begin() + 128);
    CopyFn const before = DecoderCopy();
    DecoderCopy() = &CopyBytes;
    MicroTalkStream decoder;
    Fresh(decoder, true);
    t.Eq("start", decoder.Start(data.data(), 64, 432), 0);
    std::vector<float> out(432, -1.0f);
    float *to = out.data();
    t.Eq("made", decoder.Decode(&to, 500), 432);
    DecoderCopy() = before;
    const int expected[5] = {0, 1000, -2000, 3000, 0};
    for (int i = 0; i < 5; ++i) t.Eq("raw", int(out[9 + i]), expected[i]);
    t.Eq("nothing else", std::count(out.begin(), out.end(), 0.0f), 429);
    t.Eq("busy until used up", decoder.Start(data.data(), 4, 1), 0);
}

void MicroTalkNodes(Test &t)
{
    Rig rig;
    Bytes data = Noise(13, 4096), loop = Noise(17, 4096);
    DecoderParams params{};
    params.samples = data.data();
    params.frameCount = 600;
    MicroTalkOnceNode once{};
    InitializeMicroTalkOnce(&once, &params);
    std::vector<int> results;
    const std::vector<float> out = Pull(once, 4, 256, results);
    t.Eq("plays", results[2], 1);
    t.Eq("over", results[3], -1);
    for (int i = 600; i < 768; ++i) t.Eq("silence", Bits(out[i]), 0u);
    t.Eq("digest", Digest(out.data(), 600 * 4), 0xd5664e9e2e85d81full);
    once.destroy(&once);

    params.loopSamples = loop.data();
    params.loopStart = 100;
    params.loopEnd = 299;
    MicroTalkLoopNode looped{};
    InitializeMicroTalkLoop(&looped, &params);
    results.clear();
    const std::vector<float> turns = Pull(looped, 3, 256, results);
    t.Eq("every turn alike", Digest(turns.data() + 300, 100 * 4), Digest(turns.data() + 500, 100 * 4));
    t.Eq("loop digest", Digest(turns), 0xeee8df041bc9aa94ull);
    looped.destroy(&looped);
}

} // namespace

std::vector<Case> DecoderCases()
{
    return {
        {"xa nibbles without prediction", &XaNibbles},
        {"xa shift", &XaShift},
        {"xa scalar predictors", &XaPredictorsScalar},
        {"xa sse", &XaSse},
        {"xa raw block", &XaRawBlock},
        {"xa pieces and block boundaries", &XaPieces},
        {"xa history", &XaHistory},
        {"pcm nodes, 8 and 16 bit, once and loop", &PcmNodes},
        {"xa once node", &XaOnce},
        {"xa loop node", &XaLoop},
        {"xa loop in place (revision 1)", &XaLoopInPlace},
        {"microtalk bit reader", &MicroTalkBits},
        {"microtalk noise excitation", &MicroTalkNoise},
        {"microtalk pulse codes", &MicroTalkPulses},
        {"microtalk prediction", &MicroTalkPrediction},
        {"microtalk frames", &MicroTalkFrames},
        {"microtalk half rate", &MicroTalkHalfRate},
        {"microtalk raw samples", &MicroTalkRawSamples},
        {"microtalk once and loop nodes", &MicroTalkNodes},
    };
}

} // namespace golden
