// Files (cRZFile) with and without its buffers, files as such, and the stream in memory (cRZSerializableStream).
#include "fixtures.h"

#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZSerializableStream.h"

#include <algorithm>
#include <cstring>

namespace golden {
namespace {

using namespace persist;

// Open's arguments.
constexpr uint32_t kRead = 1, kWrite = 2, kReadWrite = 3;
constexpr uint32_t kExisting = 2, kCreate = 3;
constexpr uint32_t kShareRead = 1;

// The next `count` bytes; fewer at the end.
std::string Next(cRZFile &file, uint32_t count)
{
    Bytes bytes(count);
    file.ReadWithCount(bytes.data(), count);
    bytes.resize(count);
    return TextOf(bytes);
}

void Positions(Test &t)
{
    const TemporaryFolder folder;
    cRZFile file(folder.Path("a.bin").c_str());
    t.True("no file to open", !file.Open(kRead, kExisting, kShareRead));
    t.Equal("a closed file has no position", file.Position(), -1);
    t.True("a new file", file.Open(kReadWrite, kCreate, kShareRead));
    t.True("written", file.Write("0123456789", 10));
    t.Equal("the position", file.Position(), 10);
    t.Equal("the length", file.Length(), 10);
    t.Equal("from the start", file.SeekToPosition(3), 3);
    t.Equal("four bytes", Next(file, 4), "3456");
    t.Equal("back from there", file.SeekToRelativePosition(-5), 2);
    t.Equal("from the end", file.Seek(-2, 2), 8);
    t.Equal("the last two of five", Next(file, 5), "89");
    t.Equal("the end", file.SeekToEnd(), 10);
    t.Equal("nothing is left", Next(file, 1), "");
    char bytes[4] = {'x', 'x', 'x', 0};
    file.SeekToPosition(8);
    t.True("three bytes of two are an error", !file.Read(bytes, 3));
    t.Equal("the start", file.SeekToBegin(), 0);
    t.True("one byte is written over", file.Write("X", 1));
    t.Equal("the length stays", file.Length(), 10);
    t.True("closing", file.Close());
    t.Equal("the file", TextOf(folder.Read("a.bin")), "X123456789");
}

void Lengths(Test &t)
{
    const TemporaryFolder folder;
    folder.Write("a.bin", BytesOf("0123456789"));
    cRZFile file(folder.Path("a.bin").c_str());
    t.True("a file that is there", file.Open(kReadWrite, kExisting, kShareRead));
    t.True("cut to six bytes", file.SetLength(6));
    t.Equal("the length", file.Length(), 6);
    file.SeekToBegin();
    t.Equal("what is left", Next(file, 100), "012345");
    t.True("made longer", file.SetLength(9));
    file.SeekToPosition(5);
    t.Equal("with zeros", Next(file, 100), std::string("5\0\0\0", 4));
    t.Equal("behind the end", file.SeekToPosition(12), 12);
    t.True("a byte there", file.Write("Z", 1));
    t.Equal("makes the file longer", file.Length(), 13);
    file.Close();
    t.Equal("the file", TextOf(folder.Read("a.bin")), std::string("012345\0\0\0\0\0\0Z", 13));
    t.True("a file open for reading", file.Open(kRead, kExisting, kShareRead));
    t.True("takes no bytes", !file.Write("no", 2));
    uint32_t access = 0, creation = 0, sharing = 0;
    file.GetOpenModes(&access, &creation, &sharing);
    t.Equal("its access", access, kRead);
    file.Close();
}

void Buffers(Test &t)
{
    // With buffers of every size a file reads and writes the same: random steps, against a copy in memory.
    const TemporaryFolder folder;
    uint32_t state = 12345;
    const auto random = [&](uint32_t below) {
        state = state * 1664525 + 1013904223;
        return (state >> 8) % below;
    };
    for (const int32_t size : {0, 4, 64, 1000, 4096}) {
        Bytes model = NoiseBytes(7, 3000);
        folder.Write("buffered.bin", model);
        cRZFile file(folder.Path("buffered.bin").c_str());
        file.Open(kReadWrite, kExisting, kShareRead);
        const bool set = size == 0 || file.SetBuffering(size, size);
        t.True("buffers of " + std::to_string(size) + " bytes", set);
        size_t position = 0;
        uint32_t wrong = 0;
        for (uint32_t step = 0; step < 400; ++step) {
            const uint32_t count = 1 + random(random(8) == 0 ? 1500 : 40);
            switch (random(4)) {
            case 0:
                position = random(static_cast<uint32_t>(model.size()));
                wrong += file.SeekToPosition(static_cast<int32_t>(position)) != static_cast<int32_t>(position);
                break;
            case 1: {
                if (position + count > model.size() + 200) break;
                const Bytes bytes = NoiseBytes(step + 1, count);
                wrong += !file.Write(bytes.data(), count);
                model.resize(std::max(model.size(), position + count));
                std::copy(bytes.begin(), bytes.end(), model.begin() + static_cast<ptrdiff_t>(position));
                position += count;
                break;
            }
            default: {
                const size_t end = std::min(model.size(), position + count);
                const std::string want(reinterpret_cast<const char *>(model.data()) + position, end - position);
                wrong += Next(file, count) != want;
                position = end;
            }
            }
            wrong += file.Position() != static_cast<int32_t>(position);
        }
        t.Equal("wrong steps", wrong, 0);
        t.Equal("the length", file.Length(), model.size());
        file.Close();
        t.True("the file in the end", folder.Read("buffered.bin") == model);
    }
}

void WriteBuffer(Test &t)
{
    const TemporaryFolder folder;
    cRZFile file(folder.Path("late.bin").c_str());
    file.Open(kWrite, kCreate, kShareRead);
    t.True("a write buffer", file.SetBuffering(0, 100));
    int32_t readSize = -1, writeSize = -1;
    file.GetBuffering(&readSize, &writeSize);
    t.Equal("the buffers' sizes", readSize * 1000 + writeSize, 100);
    file.Write("waiting", 7);
    t.Equal("the length counts what waits", file.Length(), 7);
    t.Equal("the file has nothing yet", folder.FileSize("late.bin"), 0);
    t.True("flushing", file.Flush());
    t.Equal("the file has it", TextOf(folder.Read("late.bin")), "waiting");
    file.Write(" more", 5);
    file.Close();
    t.Equal("closing flushes", TextOf(folder.Read("late.bin")), "waiting more");
}

void WholeFiles(Test &t)
{
    const TemporaryFolder folder;
    folder.Write("a.txt", BytesOf("the first"));
    folder.Write("b.txt", BytesOf("the second"));
    const cRZString a(folder.Path("a.txt").c_str()), b(folder.Path("b.txt").c_str()), c(folder.Path("c.txt").c_str());
    t.True("a file is there", cRZFile::PathExists(a));
    t.True("another isn't", !cRZFile::PathExists(c));
    t.Equal("a file's length", cRZFile::LengthOfPath(a), 9);
    t.Equal("no file's length", cRZFile::LengthOfPath(c), 0xffffffffu);
    t.True("a copy", cRZFile::CopyPath(a, c, 0));
    t.True("no copy over another file", !cRZFile::CopyPath(a, b, 0));
    t.Equal("it is as it was", TextOf(folder.Read("b.txt")), "the second");
    t.True("unless it is asked for", cRZFile::CopyPath(a, b, 1));
    t.Equal("the copy", TextOf(folder.Read("b.txt")), "the first");
    cRZFile file(a);
    t.True("a file is removed", file.Remove());
    t.True("it is there no more", !file.Exists());
    t.True("another gets its name", cRZFile::MovePath(c, a));
    t.Equal("the files", folder.Files(), "a.txt b.txt");
    t.True("a file is deleted by its path", PathDelete(b.AsInterface()));
    t.True("but not twice", !PathDelete(b.AsInterface()));
}

void PathOperations(Test &t)
{
    const TemporaryFolder folder;
    cRZString out;
    const cRZString path("C:\\folder.old\\name.tar.gz"), bare("C:\\folder.old\\name");
    t.True("an extension", ExtensionOf(path.AsInterface(), out.AsInterface()));
    t.Equal("the last one", out.ToChar(), ".gz");
    t.True("a folder's is none", !ExtensionOf(bare.AsInterface(), out.AsInterface()));
    FileNameOf(path.AsInterface(), out.AsInterface(), true);
    t.Equal("a file's name", out.ToChar(), "name.tar.gz");
    FileNameOf(path.AsInterface(), out.AsInterface(), false);
    t.Equal("without the extension", out.ToChar(), "name.tar");
    const cRZString drive("D"), directory("\\a\\b"), name("c"), extension("txt");
    JoinPath(&out, &drive, &directory, &name, &extension);
    t.Equal("parts joined", out.ToChar(), "D:\\a\\b\\c.txt");
    JoinPath(&out, nullptr, &directory, &name, nullptr);
    t.Equal("some of them", out.ToChar(), "\\a\\b\\c");
    t.True("a path below a folder", PathIsSubpath("c:/A", "C:\\a\\b"));
    t.True("a name that only starts the same", !PathIsSubpath("C:\\a", "C:\\ab"));
    cRZString text("abcdef");
    TrimToByteLength(&text, 4);
    t.Equal("a text cut to four bytes", text.ToChar(), "abcd");

    // New files with names nobody has.
    const cRZString here((folder.Path() + "\\").c_str()), suffix(".new");
    cRZString first("made_"), second("made_");
    t.True("a new file", MakeTempFileIn(here.AsInterface(), first.AsInterface(), suffix.AsInterface()));
    t.True("and another", MakeTempFileIn(here.AsInterface(), second.AsInterface(), suffix.AsInterface()));
    t.True("have two names", first.mString != second.mString);
    t.True("in the folder", first.mString.starts_with(folder.Path() + "\\made_") && first.mString.ends_with(".new"));
    t.Equal("both are there, and empty", cRZFile::LengthOfPath(first) + cRZFile::LengthOfPath(second), 0);
    t.True("a folder and what is in it", RemoveDirectoryPath(&here, true));
    t.True("are removed", !std::filesystem::exists(folder.Path()));
}

void MemoryStream(Test &t)
{
    cRZSerializableStream stream(1);
    cIGZOStream &out = stream;
    cIGZIStream &in = stream;
    out.SetUint8(7);
    out.SetUint16(0x1234);
    out.SetSint32(-9);
    out.SetFloat64(2.5);
    out.SetGZStr(cRZString("text").AsInterface());
    t.Equal("bytes written", stream.GetDataSize(), 1 + 2 + 4 + 8 + 1 + 4); // a short text has its length in one byte
    t.True("the room for them", stream.GetCapacity() >= stream.GetDataSize());
    uint8_t byte = 0;
    uint16_t half = 0;
    int32_t number = 0;
    double fraction = 0;
    cRZString text;
    in.GetUint8(&byte);
    in.GetUint16(&half);
    in.GetSint32(&number);
    in.GetFloat64(&fraction);
    in.GetGZStr(text.AsInterface());
    t.Equal("a byte", byte, 7);
    t.Equal("two bytes", half, 0x1234);
    t.Equal("a number", number, -9);
    t.Equal("a fraction", fraction, 2.5);
    t.Equal("a text", text.ToChar(), "text");
    t.True("nothing is left", !in.GetUint8(&byte));
    t.True("that is an error", in.GetError() != 0);
    out.SetUint16(0x5678);
    uint32_t word = 0;
    t.True("four bytes of two are refused", !in.GetUint32(&word));
    t.True("the two are still there", in.GetUint16(&half));
    t.Equal("whole", half, 0x5678);
    t.True("and the error is gone", in.GetError() == 0);
    out.SetVoid("abcdef", 6);
    in.Skip(4);
    char rest[3]{};
    in.GetVoid(rest, 2);
    t.Equal("after four are skipped", std::string(rest), "ef");
    stream.Reset();
    t.Equal("an emptied stream", stream.GetDataSize(), 0);

    // The other order of bytes.
    cRZSerializableStream swapped(0);
    static_cast<cIGZOStream &>(swapped).SetUint32(0x01020304);
    t.Equal("the high byte first", swapped.GetData()[0] * 256 + swapped.GetData()[3], 0x104);
    static_cast<cIGZIStream &>(swapped).GetUint32(&word);
    t.Equal("read back", Hex(word), "0x01020304");

    // Many bytes, in small parts.
    cRZSerializableStream big(1);
    const Bytes noise = NoiseBytes(3, 20000);
    for (size_t i = 0; i < noise.size(); i += 100) static_cast<cIGZOStream &>(big).SetVoid(noise.data() + i, 100);
    t.Equal("a stream that grew", big.GetDataSize(), 20000);
    t.Equal("its bytes", Hex(Crc32(big.GetData(), big.GetDataSize())), Hex(Crc32(noise)));
}

} // namespace

Area FileTests()
{
    return {"files and streams",
            {{"reading, writing, positions", Positions},
             {"lengths: cut, grown, written behind the end", Lengths},
             {"buffers of five sizes, 400 steps each", Buffers},
             {"what waits in the write buffer", WriteBuffer},
             {"copying, moving and removing", WholeFiles},
             {"paths and temporary files", PathOperations},
             {"the stream in memory", MemoryStream}}};
}

} // namespace golden
