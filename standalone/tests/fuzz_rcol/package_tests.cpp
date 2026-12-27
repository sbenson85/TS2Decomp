// A package file (DBPF) over a disk in memory that fails: at the n-th write or read, past a size, on seek, on flush.
//
// The segment holds its file object by value, so the disk goes in by giving that object the table of a subclass whose
// file operations work on memory; the table is put back before the segment is destroyed.
#include "areas.h"

#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "rz/cRZString.h"

namespace golden {
namespace {

using namespace rcol;

struct Disk {
    Bytes bytes;
    size_t position = 0;
    size_t capacity = ~size_t{0};
    // Calls of each kind made so far, and the first that fails; every later one fails too.
    int writes = 0, reads = 0, seeks = 0;
    int failWrite = -1, failRead = -1, failSeek = -1;
    bool failOpen = false, failFlush = false, failSysFlush = false, failSetLength = false;
    bool open = false;
};

Disk *sDisk = nullptr;

class DiskFile : public cRZFile {
public:
    bool Open(uint32_t, uint32_t, uint32_t) override
    {
        if (sDisk->failOpen) return false;
        sDisk->position = 0;
        return sDisk->open = true;
    }
    bool IsOpen() const override { return sDisk->open; }
    bool Close() override { return sDisk->open = false, true; }
    int32_t Position() const override { return static_cast<int32_t>(sDisk->position); }
    uint32_t Length() override { return static_cast<uint32_t>(sDisk->bytes.size()); }
    bool SetLength(uint32_t length) override
    {
        if (sDisk->failSetLength || length > sDisk->capacity) return false;
        sDisk->bytes.resize(length);
        return true;
    }
    int32_t SeekToBegin() override { return SeekToPosition(0); }
    int32_t SeekToEnd() override { return SeekToPosition(static_cast<int32_t>(sDisk->bytes.size())); }
    int32_t SeekToRelativePosition(int32_t offset) override { return SeekToPosition(Position() + offset); }
    int32_t SeekToPosition(int32_t position) override
    {
        if (sDisk->failSeek >= 0 && sDisk->seeks++ >= sDisk->failSeek) return -1;
        sDisk->position = position < 0 ? 0 : static_cast<size_t>(position);
        return static_cast<int32_t>(sDisk->position);
    }
    int32_t Seek(int32_t offset, uint32_t origin) override
    {
        const int32_t from = origin == 0 ? 0 : origin == 1 ? Position() : static_cast<int32_t>(sDisk->bytes.size());
        return SeekToPosition(from + offset);
    }
    bool Read(void *dst, uint32_t length) override
    {
        const uint32_t wanted = length;
        return ReadWithCount(dst, length) && length == wanted;
    }
    bool ReadWithCount(void *dst, uint32_t &length) override
    {
        if (sDisk->failRead >= 0 && sDisk->reads++ >= sDisk->failRead) return length = 0, false;
        const size_t size = sDisk->bytes.size(), at = sDisk->position;
        const size_t there = at >= size ? 0 : size - at;
        if (length > there) length = static_cast<uint32_t>(there);
        if (length) std::memcpy(dst, sDisk->bytes.data() + at, length);
        sDisk->position += length;
        return true;
    }
    bool Write(const void *src, uint32_t length) override { return WriteWithCount(src, length); }
    bool WriteWithCount(const void *src, uint32_t &length) override
    {
        if (sDisk->failWrite >= 0 && sDisk->writes++ >= sDisk->failWrite) return length = 0, false;
        const size_t at = sDisk->position;
        if (at + length > sDisk->capacity) return length = 0, false;
        if (sDisk->bytes.size() < at + length) sDisk->bytes.resize(at + length);
        if (length) std::memcpy(sDisk->bytes.data() + at, src, length);
        sDisk->position += length;
        return true;
    }
    bool Flush() override { return !sDisk->failFlush; }
    bool SysFlush() override { return !sDisk->failSysFlush; }
};

// A packed file segment on `disk`, open when `opened`.
class Mounted {
public:
    Mounted(Disk &disk, bool write) : mFile(new cGZDBSegmentPackedFile)
    {
        sDisk = &disk;
        mFile->AddRef();
        DiskFile table;
        mVictim = reinterpret_cast<void **>(mFile->GetFile());
        mOwn = *mVictim;
        *mVictim = *reinterpret_cast<void **>(&table);
        Segment().Init();
        Segment().SetPath(cRZString("memory.package"));
        mFile->SetCompactRatio(1e9f); // compacting goes through temporary files on the real disk
        opened = Segment().Open(true, write) != 0;
    }
    ~Mounted()
    {
        if (opened) Segment().Close();
        mFile->Shutdown();
        *mVictim = mOwn;
        mFile->Release();
    }
    Mounted(const Mounted &) = delete;
    Mounted &operator=(const Mounted &) = delete;
    cIGZPersistDBSegment &Segment() const { return *mFile; }

    bool opened = false;

private:
    cGZDBSegmentPackedFile *mFile;
    void **mVictim = nullptr;
    void *mOwn = nullptr;
};

constexpr uint32_t kRecords = 3;
cGZPersistResourceKey Key(uint32_t n) { return {0x2026d0c5, 0x7f000001, n + 1, 0}; }
Bytes Content(uint32_t n)
{
    Bytes bytes(n == 2 ? 600 : 40 + 24 * n);
    for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<uint8_t>(n * 37 + i * (n + 1));
    return bytes;
}

// Writes records [first, last) and commits; how many of the calls said no.
int WriteRecords(Disk &disk, uint32_t first, uint32_t last)
{
    Mounted file(disk, true);
    if (!file.opened) return -1;
    int no = 0;
    for (uint32_t n = first; n < last; ++n) {
        const Bytes bytes = Content(n);
        no += !file.Segment().WriteRecord(Key(n), bytes.data(), static_cast<uint32_t>(bytes.size()));
    }
    no += file.Segment().Flush() == 0;
    return no;
}

struct Found {
    bool opened = false;
    int sound = 0, absent = 0, failed = 0, wrong = 0;
};

Found ReadRecords(Disk &disk, uint32_t count = kRecords)
{
    Found found;
    Mounted file(disk, false);
    found.opened = file.opened;
    if (!file.opened) return found;
    for (uint32_t n = 0; n < count; ++n) {
        uint32_t size = file.Segment().GetRecordSize(Key(n));
        if (size == 0xffffffffu) {
            ++found.absent;
            continue;
        }
        Bytes bytes(size > 0x10000 ? 0 : size);
        if (bytes.empty() || !file.Segment().ReadRecord(Key(n), bytes.data(), &size)) ++found.failed;
        else if (bytes == Content(n)) ++found.sound;
        else ++found.wrong;
    }
    return found;
}

std::string Show(const Found &f)
{
    if (!f.opened) return "shut";
    return std::to_string(f.sound) + " sound " + std::to_string(f.absent) + " absent " + std::to_string(f.failed) +
           " failed " + std::to_string(f.wrong) + " wrong";
}

// Runs of equal answers, "first..last: answer; ".
struct Runs {
    std::string text, what;
    int first = 0, last = 0;
    void Add(int n, const std::string &answer)
    {
        if (!what.empty() && answer == what) {
            last = n;
            return;
        }
        Close();
        what = answer, first = last = n;
    }
    std::string Close()
    {
        if (!what.empty()) text += std::to_string(first) + ".." + std::to_string(last) + ": " + what + "; ";
        what.clear();
        return text;
    }
};

Disk Sound()
{
    Disk disk;
    WriteRecords(disk, 0, kRecords);
    disk.writes = disk.reads = disk.seeks = 0;
    return disk;
}

void SoundInMemory(Test &t)
{
    Disk disk;
    t.Equal("calls that said no", WriteRecords(disk, 0, kRecords), 0);
    t.Equal("package size", disk.bytes.size(), 569u);
    t.Equal("read back", Show(ReadRecords(disk)), "3 sound 0 absent 0 failed 0 wrong");
}

void WritesStop(Test &t)
{
    Runs runs;
    for (int k = 0; k < 40; ++k) {
        Disk disk;
        disk.failWrite = k;
        const int no = WriteRecords(disk, 0, kRecords);
        disk.failWrite = -1;
        runs.Add(k, "said no " + std::to_string(no) + ", " + Show(ReadRecords(disk)));
    }
    t.Equal("first failing write: calls refused, what a good disk then reads", runs.Close(),
                    "0..0: said no -1, shut; "
                    "1..1: said no 4, 0 sound 3 absent 0 failed 0 wrong; "
                    "2..2: said no 3, 0 sound 3 absent 0 failed 0 wrong; "
                    "3..3: said no 2, 0 sound 3 absent 0 failed 0 wrong; "
                    "4..6: said no 1, 0 sound 3 absent 0 failed 0 wrong; "
                    "7..39: said no 0, 3 sound 0 absent 0 failed 0 wrong; ");
}

void DiskFills(Test &t)
{
    Runs runs;
    for (int k = 0; k <= 570; ++k) {
        Disk disk;
        disk.capacity = k;
        const int no = WriteRecords(disk, 0, kRecords);
        disk.capacity = ~size_t{0};
        runs.Add(k, "said no " + std::to_string(no) + ", " + Show(ReadRecords(disk)));
    }
    t.Equal("disk size: calls refused, what is then read", runs.Close(),
                    "0..95: said no -1, shut; "
                    "96..155: said no 3, 0 sound 3 absent 0 failed 0 wrong; "
                    "156..199: said no 2, 1 sound 2 absent 0 failed 0 wrong; "
                    "200..239: said no 2, 0 sound 3 absent 0 failed 0 wrong; "
                    "240..472: said no 1, 2 sound 1 absent 0 failed 0 wrong; "
                    "473..568: said no 1, 0 sound 3 absent 0 failed 0 wrong; "
                    "569..570: said no 0, 3 sound 0 absent 0 failed 0 wrong; ");
}

void AppendStops(Test &t)
{
    Runs runs;
    for (int k = 0; k < 40; ++k) {
        Disk disk;
        WriteRecords(disk, 0, 2);
        disk.writes = 0;
        disk.failWrite = k;
        const int no = WriteRecords(disk, 2, 3);
        disk.failWrite = -1;
        runs.Add(k, "said no " + std::to_string(no) + ", " + Show(ReadRecords(disk)));
    }
    t.Equal("adding a third record: the two there stay", runs.Close(),
                    "0..0: said no 2, 2 sound 1 absent 0 failed 0 wrong; "
                    "1..4: said no 1, 2 sound 1 absent 0 failed 0 wrong; "
                    "5..39: said no 0, 3 sound 0 absent 0 failed 0 wrong; ");
}

void ReadsStop(Test &t)
{
    const Disk good = Sound();
    Runs runs;
    for (int k = 0; k < 40; ++k) {
        Disk disk = good;
        disk.failRead = k;
        runs.Add(k, Show(ReadRecords(disk)));
    }
    t.Equal("first failing read: what is read", runs.Close(),
                    "0..2: shut; "
                    "3..3: 0 sound 0 absent 3 failed 0 wrong; "
                    "4..4: 1 sound 0 absent 2 failed 0 wrong; "
                    "5..5: 2 sound 0 absent 1 failed 0 wrong; "
                    "6..39: 3 sound 0 absent 0 failed 0 wrong; ");
}

void SeeksStop(Test &t)
{
    const Disk good = Sound();
    Runs runs;
    for (int k = 0; k < 40; ++k) {
        Disk disk = good;
        disk.failSeek = k;
        runs.Add(k, Show(ReadRecords(disk)));
    }
    t.Equal("first failing seek: what is read", runs.Close(),
                    "0..2: shut; "
                    "3..3: 0 sound 0 absent 3 failed 0 wrong; "
                    "4..4: 1 sound 0 absent 2 failed 0 wrong; "
                    "5..5: 2 sound 0 absent 1 failed 0 wrong; "
                    "6..39: 3 sound 0 absent 0 failed 0 wrong; ");
}

void OpenRefused(Test &t)
{
    Disk disk;
    disk.failOpen = true;
    t.Equal("writing", WriteRecords(disk, 0, kRecords), -1);
    t.Equal("nothing written", disk.bytes.size(), 0u);
    Disk good = Sound();
    good.failOpen = true;
    t.Equal("reading", Show(ReadRecords(good)), "shut");
}

void CommitRefused(Test &t)
{
    for (const bool sys : {false, true}) {
        Disk disk;
        (sys ? disk.failSysFlush : disk.failFlush) = true;
        const std::string name = sys ? "system flush" : "flush";
        t.Equal(name + ": Flush says no", WriteRecords(disk, 0, kRecords), 1);
        t.Equal(name + ": the records are there", Show(ReadRecords(disk)), "3 sound 0 absent 0 failed 0 wrong");
    }
    Disk disk;
    disk.failSetLength = true;
    t.Equal("length: writes and Flush say no", WriteRecords(disk, 0, kRecords), 3);
    t.Equal("length: only the header", disk.bytes.size(), 96u);
}

} // namespace

Area PackageStreamFuzz()
{
    return {"package backing stream",
            {{"package: written and read in memory", SoundInMemory},
             {"package: writes stop at every call", WritesStop},
             {"package: the disk fills at every size", DiskFills},
             {"package: adding a record, writes stop", AppendStops},
             {"package: reads stop at every call", ReadsStop},
             {"package: seeks fail at every call", SeeksStop},
             {"package: the file does not open", OpenRefused},
             {"package: flush and length refused", CommitRefused}}};
}

} // namespace golden
