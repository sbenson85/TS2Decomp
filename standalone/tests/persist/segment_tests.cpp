// The other database segments: a folder whose files are records (cGZDBSegmentDirectoryFiles) and a folder of packages
// that act as one (cGZPersistDBSegmentMultiPackedFiles).
#include "fixtures.h"

#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cGZPersistDBSegmentMultiPackedFiles.h"

namespace golden {
namespace {

using namespace persist;
using Access = Package::Access;
using Record = cRZAutoRefCount<cIGZPersistDBRecord>;

// A folder segment with files "*.tst" and "*.dat" of our two types.
class LooseFiles {
public:
    explicit LooseFiles(const TemporaryFolder &folder) : mSegment(new cGZDBSegmentDirectoryFiles)
    {
        mSegment->AddRef();
        Files().Init();
        Files().SetPath(cRZString(folder.Path().c_str()));
        Files().SetGroupID(kGroup);
        Files().AddExtension(kType, cRZString("tst"));
        Files().AddExtension(kOtherType, cRZString("dat"));
    }
    ~LooseFiles()
    {
        Files().Shutdown();
        mSegment->Release();
    }
    LooseFiles(const LooseFiles &) = delete;
    LooseFiles &operator=(const LooseFiles &) = delete;

    cIGZPersistDBSegmentDirectoryFiles &Files() const { return *mSegment; }
    cIGZPersistDBSegment &Segment() const { return *Files().AsPersistDBSegment(); }

    std::string NameOf(const cGZPersistResourceKey &key) const
    {
        cRZString name;
        return Files().GetFileName(&key, name.AsInterface()) ? name.ToChar() : "none";
    }
    std::string Read(const cGZPersistResourceKey &key) const
    {
        uint32_t size = Segment().GetRecordSize(key);
        if (size == Package::kNoRecord) return "none";
        Bytes bytes(size + 1);
        Segment().ReadRecord(key, bytes.data(), &size);
        bytes.resize(size);
        return TextOf(bytes);
    }

private:
    cGZDBSegmentDirectoryFiles *mSegment;
};

void FolderFiles(Test &t)
{
    const TemporaryFolder folder;
    folder.Write("00000010.tst", BytesOf("sixteen"));
    folder.Write("000000ff.dat", BytesOf("two hundred and fifty-five"));
    folder.Write("readme.txt", BytesOf("no resource"));
    const LooseFiles files(folder);
    t.True("the folder opens", files.Files().Open(true, true) != 0);
    t.Equal("records", files.Segment().GetRecordCount(nullptr), 2);
    t.Equal("a file's text", files.Read(Key(0x10)), "sixteen");
    t.Equal("another type's", files.Read(Key(0xff, kOtherType)), "two hundred and fifty-five");
    t.Equal("no file, no record", files.Read(Key(0x11)), "none");
    t.Equal("a file's name", files.NameOf(Key(0x10)), "00000010.tst");

    Record record;
    t.True("a new record", files.Segment().CreateNewRecord(Key(0x20), record.AsOut()));
    if (!t.True("is there", record.Get() != nullptr)) return;
    record->WriteBytes("a new file", 10);
    t.True("it is closed", files.Segment().CloseRecord(record.Get()));
    record = nullptr;
    t.Equal("it is a file", folder.Files(), "00000010.tst 00000020.tst 000000ff.dat readme.txt");
    t.Equal("with its bytes", TextOf(folder.Read("00000020.tst")), "a new file");
    t.True("a record is deleted", files.Segment().DeleteRecord(Key(0x10)));
    t.Equal("so is its file", folder.Files(), "00000020.tst 000000ff.dat readme.txt");
    t.True("it is not deleted twice", !files.Segment().DeleteRecord(Key(0x10)));
    t.Equal("records in the end", files.Segment().GetRecordCount(nullptr), 2);
}

void FolderAbort(Test &t)
{
    const TemporaryFolder folder;
    folder.Write("00000001.tst", BytesOf("as it was"));
    const LooseFiles files(folder);
    files.Files().Open(true, true);
    Record record;
    const cGZPersistResourceKey key = Key(1);
    t.True("a file opens for writing", files.Files().OpenRecordForWrite(&key, record.AsOut()));
    if (!t.True("there is a record", record.Get() != nullptr)) return;
    record->WriteBytes("something else that is longer", 29);
    t.True("it is not deleted while it is open", !files.Segment().DeleteRecord(key));
    t.True("what was written is dropped", files.Segment().AbortRecord(record.Get()));
    record = nullptr;
    t.Equal("the file is as it was", TextOf(folder.Read("00000001.tst")), "as it was");
    t.Equal("no other file is left", folder.Files(), "00000001.tst");
}

void FolderNames(Test &t)
{
    const TemporaryFolder folder;
    const LooseFiles files(folder);
    files.Files().Open(true, true);
    const auto keyOf = [&](const char *name, const char *extension) {
        cGZPersistResourceKey key{};
        const cRZString base(name), ending(extension);
        if (!files.Files().KeyFromFileName(base.AsInterface(), ending.AsInterface(), &key)) return std::string("none");
        return Hex(key.type) + " " + Hex(key.group) + " " + Hex(key.instance);
    };
    t.Equal("a name of eight digits", keyOf("0000abcd", "tst"), "0x7e570001 0x0a0b0c0d 0x0000abcd");
    t.Equal("another extension", keyOf("0000abcd", "dat"), "0x7e570002 0x0a0b0c0d 0x0000abcd");
    t.Equal("no such extension", keyOf("0000abcd", "txt"), "none");
    const auto nameOf = [&](const cGZPersistResourceKey &key) {
        cRZString base, ending;
        if (!files.Files().GetFileNameFromKey(&key, base.AsInterface(), ending.AsInterface())) return std::string("none");
        return base.mString + "." + ending.mString;
    };
    t.Equal("the name of a key", nameOf(Key(0xabcd)), "0000abcd.tst");
    t.Equal("another group's has the group behind", nameOf(Key(0xabcd, kType, 0x12)), "0000abcd00000012.tst");
    t.Equal("a type without an extension has none", nameOf(Key(1, 0x1234)), "none");
    // The path ends with a separator, whoever gives it.
    t.Equal("the folder's path", std::string(files.Files().GetPathString()->ToChar()), folder.Path() + "\\");
    t.True("it doesn't change while the folder is open", !files.Files().SetPath(cRZString("elsewhere")));

    cGZPersistResourceKey fresh{};
    t.True("a key nobody uses", files.Files().NewKey(kOtherType, &fresh));
    t.Equal("the first", fresh.instance, 1);
    t.Equal("in the folder's group", Hex(fresh.group), Hex(kGroup));
    files.Files().NewKey(kOtherType, &fresh);
    t.Equal("the next", fresh.instance, 2);
}

void FolderRefresh(Test &t)
{
    const TemporaryFolder folder;
    folder.Write("00000001.tst", BytesOf("one"));
    folder.Write("00000002.tst", BytesOf("two"));
    const LooseFiles files(folder);
    files.Files().Open(true, false);
    t.True("nothing changed", !files.Files().Refresh());
    folder.Write("00000003.tst", BytesOf("three"));
    std::filesystem::remove(folder.Path("00000001.tst"));
    t.Equal("a new file is not seen", files.Read(Key(3)), "none");
    t.True("until the folder is read again", files.Files().Refresh());
    t.Equal("the new file", files.Read(Key(3)), "three");
    t.Equal("the removed file", files.Read(Key(1)), "none");
    t.Equal("the one that stayed", files.Read(Key(2)), "two");
    t.Equal("records", files.Segment().GetRecordCount(nullptr), 2);
}

void PackageFolder(Test &t)
{
    const Services services;
    const TemporaryFolder folder;
    {
        const Package first(folder.Path("a.package"), Access::kWrite);
        first.Write(Key(1), BytesOf("one of a"));
        first.Write(Key(2), BytesOf("two of a"));
        const Package second(folder.Path("b.package"), Access::kWrite);
        second.Write(Key(2), BytesOf("two of b"));
        second.Write(Key(3), BytesOf("three of b"));
        const Package other(folder.Path("c.other"), Access::kWrite);
        other.Write(Key(4), BytesOf("not asked for"));
    }
    const cRZAutoRefCount<cGZPersistDBSegmentMultiPackedFiles> packages(new cGZPersistDBSegmentMultiPackedFiles);
    cIGZPersistDBSegment &segment = *packages.Get();
    const auto read = [&](uint32_t instance) {
        if (!segment.TestForRecord(Key(instance))) return std::string("none");
        uint32_t size = segment.GetRecordSize(Key(instance));
        Bytes bytes(size);
        segment.ReadRecord(Key(instance), bytes.data(), &size);
        return TextOf(bytes);
    };
    segment.Init();
    segment.SetPath(cRZString(folder.Path().c_str()));
    packages->SetPattern(cRZString("*.package"));
    t.True("a folder of packages is not written", segment.Open(true, true) == 0);
    if (!t.True("it is read", segment.Open(true, false) != 0)) return;
    t.True("it is open", segment.IsOpen());
    t.Equal("packages", packages->ItemCount(), 2);
    t.Equal("records with different keys", segment.GetRecordCount(nullptr), 3);
    t.Equal("a record of the first", read(1), "one of a");
    t.Equal("one that both have: the later package's", read(2), "two of b");
    t.Equal("one of the second", read(3), "three of b");
    t.Equal("one of a file with another name", read(4), "none");
    Record record;
    t.True("a record opens", segment.OpenRecord(Key(3), record.AsOut(), 1));
    char text[6]{};
    if (record.Get() != nullptr) record->ReadBytes(text, 5);
    t.Equal("its first bytes", std::string(text), "three");
    t.True("it is closed", segment.CloseRecord(record.Get()));
    record = nullptr;
    t.True("nothing is written", !segment.WriteRecord(Key(5), "x", 1));
    t.True("nothing is deleted", !segment.DeleteRecord(Key(1)));
    cRZAutoRefCount<cIGZPersistDBSegment> package;
    t.True("the package of a key", packages->GetItem(Key(1), package.AsOut()));
    t.Equal("has two records", package.Get() ? package->GetRecordCount(nullptr) : 0, 2);
    package = nullptr;
    t.True("the folder is closed", segment.Close() != 0);
    t.Equal("without packages then", packages->ItemCount(), 0);
    segment.Shutdown();
}

} // namespace

Area SegmentTests()
{
    return {"folders",
            {{"files as records", FolderFiles},
             {"a file whose changes are dropped", FolderAbort},
             {"file names and keys", FolderNames},
             {"files that come and go", FolderRefresh},
             {"packages as one", PackageFolder}}};
}

} // namespace golden
