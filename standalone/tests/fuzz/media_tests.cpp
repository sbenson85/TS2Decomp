// Image files (the Gimex reader), Speex sound, MP3 frames (CMpegBase) and MAD sound that are cut off or wrong.
#include "fuzz.h"

#include "audio/CMpegBase.h"
#include "audio/cGZSpeexCodec.h"
#include "audio/cTSAudioResourceMemory.h"
#include "gz/Gimex.h"
#include "gz/MadCowCodec.h"
#include "gz/cGZGimexReader.h"

#include <algorithm>
#include <cstdlib>
#include <memory>

namespace golden {
namespace {

using namespace fuzz;

// ---- images ----

constexpr uint32_t kPng = 4, kBmp = 5, kTga = 6;

struct ReleaseObject {
    template <class T> void operator()(T *object) const { object->Release(); }
};

struct Picture {
    bool recognised = false;
    bool read = false;
    int32_t width = 0, height = 0;
    std::vector<uint32_t> pixels;
};

// Reads the first frame of a file, when its size is one that can be held.
Picture ReadImage(FaultFile &file, uint32_t format = gimex::kProbe)
{
    Picture picture;
    file.SeekToBegin();
    std::unique_ptr<cGZGimexReader, ReleaseObject> reader(new cGZGimexReader);
    reader->AddRef();
    if (!reader->SetStream(file.AsStream())) return picture;
    int32_t frames = 0;
    if (!reader->Open(format, &frames)) return picture;
    picture.recognised = true;
    if (gimex::Info *const info = frames > 0 ? reader->GetInfo(0) : nullptr) {
        picture.width = info->width;
        picture.height = info->height;
        if (info->width > 0 && info->height > 0 && info->width <= 512 && info->height <= 512 &&
            (info->bitsPerPixel == 32 || info->bitsPerPixel == 8)) {
            picture.pixels.resize(static_cast<size_t>(info->width) * info->height);
            picture.read = reader->Read(info, picture.pixels.data(), info->width * info->bitsPerPixel / 8);
        }
        reader->FreeInfo(info);
    }
    reader->Close();
    return picture;
}

void PutLe(Bytes &bytes, uint32_t value, int count)
{
    for (int i = 0; i < count; ++i) bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

// An uncompressed 24-bit bitmap.
Bytes Bitmap(uint32_t width, uint32_t height)
{
    Bytes bytes = BytesOf("BM");
    const uint32_t row = (width * 3 + 3) / 4 * 4;
    PutLe(bytes, 54 + row * height, 4);
    PutLe(bytes, 0, 4);
    PutLe(bytes, 54, 4);
    PutLe(bytes, 40, 4);
    PutLe(bytes, width, 4);
    PutLe(bytes, height, 4);
    PutLe(bytes, 1, 2);
    PutLe(bytes, 24, 2);
    for (int i = 0; i < 6; ++i) PutLe(bytes, 0, 4);
    for (uint32_t i = 0; i < row * height; ++i) bytes.push_back(static_cast<uint8_t>(i * 7));
    return bytes;
}

// An uncompressed 32-bit Targa.
Bytes Targa(uint16_t width, uint16_t height)
{
    Bytes bytes = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    PutLe(bytes, width, 2);
    PutLe(bytes, height, 2);
    bytes.push_back(32);
    bytes.push_back(8);
    for (uint32_t i = 0; i < uint32_t{width} * height * 4; ++i) bytes.push_back(static_cast<uint8_t>(i * 5));
    return bytes;
}

void SoundImages(Test &t)
{
    FaultFile bitmap(Bitmap(8, 6)), targa(Targa(8, 6));
    const Picture first = ReadImage(bitmap), second = ReadImage(targa, kTga);
    t.True("a bitmap is read", first.read && first.width == 8 && first.height == 6);
    t.True("a Targa is read", second.read && second.width == 8 && second.height == 6);
    t.Equal("the files are let go", bitmap.mRefCount + targa.mRefCount, 2);
}

void UnknownImages(Test &t)
{
    Random random(51);
    for (const Bytes &bytes : {Bytes(), BytesOf("B"), BytesOf("MB and more"), Bytes(64), BytesOf("\x89PNX\r\n"),
                               random.Noise(3), random.Noise(17)}) {
        FaultFile file(bytes);
        t.True("no format takes it", !ReadImage(file).recognised);
        t.Equal("the file is let go", file.mRefCount, 1);
    }
}

void CutBitmaps(Test &t)
{
    const Bytes bytes = Bitmap(8, 6);
    size_t answered = 0, whole = 0;
    FaultFile sound(bytes);
    const Picture full = ReadImage(sound, kBmp);
    for (size_t length = 0; length < bytes.size(); ++length, ++answered) {
        FaultFile file(Bytes(bytes.begin(), bytes.begin() + length));
        const Picture picture = ReadImage(file, kBmp);
        whole += picture.read && picture.pixels == full.pixels;
    }
    t.Equal("every cut got an answer", answered, bytes.size());
    t.Equal("no cut file reads as the whole one", whole, 0);
}

void ImagesFromAFailingDisk(Test &t)
{
    for (const auto &[bytes, format] : {std::pair{Bitmap(8, 6), kBmp}, std::pair{Targa(8, 6), kTga}}) {
        FaultFile sound(bytes);
        const Picture full = ReadImage(sound, format);
        size_t refused = 0, wrong = 0;
        for (uint32_t budget = 0; budget < bytes.size(); ++budget) {
            FaultFile file(bytes, budget);
            const Picture picture = ReadImage(file, format);
            refused += file.mRefused != 0;
            wrong += file.mRefused == 0 && picture.read && picture.pixels != full.pixels;
        }
        t.True("reads were refused", refused != 0);
        t.Equal("a picture read without a refusal is the right one", wrong, 0);
    }
}

void EmptyImages(Test &t)
{
    for (const auto &[bytes, format] : {std::pair{Bitmap(0, 0), kBmp}, std::pair{Bitmap(0, 6), kBmp},
                                        std::pair{Targa(0, 0), kTga}, std::pair{Targa(8, 0), kTga}}) {
        FaultFile file(bytes);
        const Picture picture = ReadImage(file, format);
        t.True("an image with no pixels gives none", picture.pixels.empty());
    }
}

void CutPngs(Test &t)
{
    // A signature and a header chunk that stops, or whose checksum is wrong.
    const Bytes head = {0x89, 'P', 'N', 'G', 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
                        0,    0,   0,   4,   0,    0,    0,    4,    8, 6, 0, 0,  0,   1,   2,   3,  4};
    size_t read = 0;
    for (size_t length = 0; length <= head.size(); ++length) {
        FaultFile file(Bytes(head.begin(), head.begin() + length));
        read += ReadImage(file, kPng).read;
    }
    t.Equal("no picture from a header alone", read, 0);
}

// ---- Speex ----

class Tape : public cTSAudioResourceMemorySerialRecord {
public:
    explicit Tape(Bytes bytes = {}) : cTSAudioResourceMemorySerialRecord(nullptr), mBytes(std::move(bytes)) { AddRef(); }
    bool GetFieldVoid(void *out, uint32_t size) override
    {
        if (size > mBytes.size() - mAt) return false;
        if (size) std::memcpy(out, mBytes.data() + mAt, size);
        mAt += size;
        return true;
    }
    bool SetFieldVoid(const void *data, uint32_t size) override
    {
        if (mBytes.size() + size > mRoom) return false;
        const auto *bytes = static_cast<const uint8_t *>(data);
        mBytes.insert(mBytes.end(), bytes, bytes + size);
        return true;
    }
    uint32_t GetSize() override { return static_cast<uint32_t>(mBytes.size()); }
    uint32_t GetPosition() override { return static_cast<uint32_t>(mAt); }
    bool SeekAbsolute(uint32_t position) override
    {
        if (position > mBytes.size()) return false;
        mAt = position;
        return true;
    }
    bool Close() override { return true; }
    cIGZIStream *In()
    {
        void *stream = nullptr;
        QueryInterface(0x051b11bd, &stream); // cIGZIStream
        Release();
        return static_cast<cIGZIStream *>(stream);
    }
    cIGZOStream *Out() { return GetOStream(0); }

    Bytes mBytes;
    size_t mAt = 0;
    size_t mRoom = ~size_t{0};
};

struct Codec {
    cGZSpeexCodec *const p = cGZSpeexCodec::Create();
    Codec() { p->AddRef(); }
    ~Codec() { p->Release(); }
    Codec(const Codec &) = delete;
    Codec &operator=(const Codec &) = delete;
};

constexpr uint32_t kSound = 640, kHeader = 15;

Bytes EncodedSound(int32_t mode)
{
    std::srand(1);
    std::vector<int16_t> sound(kSound);
    for (uint32_t i = 0; i < kSound; ++i) sound[i] = static_cast<int16_t>((i % 32) * 500 - 8000);
    Tape tape;
    const Codec codec;
    codec.p->StartEncoding(tape.Out(), mode, kSound * 2);
    codec.p->Encode(tape.Out(), sound.data(), kSound);
    codec.p->StopEncoding(tape.Out());
    return tape.mBytes;
}

// Whether all the sound comes out of the bytes.
bool Decodes(const Bytes &bytes, uint32_t count = kSound)
{
    std::srand(1);
    Tape tape(bytes);
    const Codec codec;
    if (!codec.p->StartDecoding(tape.In())) return false;
    std::vector<int16_t> out(count);
    uint32_t got = count;
    return codec.p->Decode(tape.In(), out.data(), &got) && got == count;
}

void SpeexCuts(Test &t)
{
    const Bytes bytes = EncodedSound(0);
    t.True("the whole sound", Decodes(bytes));
    size_t taken = 0;
    for (size_t length = 0; length < bytes.size(); ++length) taken += Decodes(Bytes(bytes.begin(), bytes.begin() + length));
    t.Equal("cut sounds that give every sample", taken, 0);
}

void SpeexHeaders(Test &t)
{
    const Bytes bytes = EncodedSound(0);
    const auto starts = [](const Bytes &header) {
        Tape tape(header);
        const Codec codec;
        return codec.p->StartDecoding(tape.In());
    };
    t.True("a sound header", starts(bytes));
    for (uint32_t length = 0; length < kHeader; ++length)
        t.True("a header cut off", !starts(Bytes(bytes.begin(), bytes.begin() + length)));
    for (const size_t at : {size_t{0}, size_t{3}, size_t{4}}) {
        Bytes wrong = bytes;
        wrong[at] ^= 0x55;
        t.True("a wrong mark or version", !starts(wrong));
    }
}

void SpeexDamaged(Test &t)
{
    Random random(61);
    for (const int32_t mode : {0, 1, 2}) {
        const Bytes bytes = EncodedSound(mode);
        size_t answered = 0;
        for (int i = 0; i < 40; ++i, ++answered) {
            Bytes changed = bytes;
            for (int n = 0; n < 4; ++n)
                changed[kHeader + random.Below(static_cast<uint32_t>(bytes.size() - kHeader))] ^=
                    static_cast<uint8_t>(1 + random.Below(255));
            Decodes(changed);
        }
        t.Equal("every damaged sound got an answer", answered, 40);
        t.True("the sound one still decodes", Decodes(bytes));
    }
}

void SpeexFullDisk(Test &t)
{
    const Bytes bytes = EncodedSound(0);
    std::vector<int16_t> sound(kSound, 100);
    size_t failed = 0, rooms = 0, over = 0;
    for (size_t room = 0; room < bytes.size(); ++room, ++rooms) {
        Tape tape;
        tape.mRoom = room;
        const Codec codec;
        std::srand(1);
        const bool started = codec.p->StartEncoding(tape.Out(), 0, kSound * 2);
        failed += !started;
        if (started) {
            codec.p->Encode(tape.Out(), sound.data(), kSound);
            codec.p->StopEncoding(tape.Out());
        }
        over += tape.mBytes.size() > room;
    }
    // Only the header's failure is reported; a frame the disk refuses is dropped, as in the original.
    t.Equal("a header that does not fit is reported", failed, kHeader);
    t.Equal("nothing is written past the room", over, 0);
    t.True("there were rooms to try", rooms > 10);
}

// ---- MP3 ----

void Mp3Headers(Test &t)
{
    // Every layer, rate and mode field of MPEG-1 and MPEG-2.
    auto decoder = std::make_unique<CMpegBase>();
    size_t taken = 0, wrong = 0;
    for (uint32_t low = 0; low < 0x100000; low += 0x40) wrong += decoder->ReadHeader(low); // no sync
    for (uint32_t fields = 0; fields < 0x100000; fields += 0x40) taken += decoder->ReadHeader(0xfff00000u | fields);
    t.Equal("headers without the sync that are taken", wrong, 0);
    t.True("headers with it are", taken > 1000);
    t.True("but not all", taken < 0x4000);
}

void Mp3Noise(Test &t)
{
    Random random(71);
    size_t decoded = 0, refused = 0;
    for (int i = 0; i < 300; ++i) {
        const uint32_t header = i % 2 ? 0xfffb90c0u : 0xfffb9000u;
        constexpr uint32_t kBytes = 417;
        Bytes frame = random.Noise(kBytes);
        for (int b = 0; b < 4; ++b) frame[b] = static_cast<uint8_t>(header >> (24 - 8 * b));
        if (i % 3 == 0) std::fill(frame.begin() + 4, frame.end(), static_cast<uint8_t>(i % 2 ? 0xff : 0));
        const Guarded input(frame);
        auto decoder = std::make_unique<CMpegBase>();
        decoder->Start(input.Data(), 0);
        std::vector<int16_t> samples(4608);
        ++(decoder->DecodeFrame(samples.data()) ? decoded : refused);
    }
    t.Equal("every frame got an answer", decoded + refused, 300);
    const Guarded silent(Bytes{0, 0, 0, 0});
    auto decoder = std::make_unique<CMpegBase>();
    decoder->Start(silent.Data(), 0);
    int16_t samples[2] = {};
    t.True("no frame at all is refused", !decoder->DecodeFrame(samples));
}

// ---- MAD sound ----

void MadSound(Test &t)
{
    madcow::SampleRing ring;
    ring.Reset();
    Random random(81);
    const Guarded noise(random.Noise(15 * 200));
    t.True("noise blocks are sound", ring.DecodeMono(noise.Data(), 200));
    t.Equal("28 samples a block", ring.Held(), 5600);
    const Guarded little(16);
    t.Equal("no more is taken than asked", ring.Take(little.Data(), 16), 16);
    bool full = false;
    const Bytes blocks = random.Noise(15 * 700);
    for (int i = 0; i < 20 && !full; ++i) full = !ring.DecodeStereo(blocks.data(), blocks.data(), 700);
    t.True("a ring that fills up says so", full);
}

} // namespace

Area MediaFuzz()
{
    return {"images, sound and video",
            {{"sound images", SoundImages},
             {"images: no format", UnknownImages},
             {"images: a bitmap cut at every byte", CutBitmaps},
             {"images: a disk that stops", ImagesFromAFailingDisk},
             {"images: no pixels", EmptyImages},
             {"images: a PNG header alone", CutPngs},
             {"Speex: cut at every byte", SpeexCuts},
             {"Speex: bad headers", SpeexHeaders},
             {"Speex: damaged frames", SpeexDamaged},
             {"Speex: a full disk", SpeexFullDisk},
             {"MP3: every header", Mp3Headers},
             {"MP3: noise in frames", Mp3Noise},
             {"MAD: noise as sound", MadSound}}};
}

} // namespace golden
