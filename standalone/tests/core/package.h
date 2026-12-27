#pragma once
// A package file (DBPF) opened through the engine's segment class: closed and given back at the end of the scope.
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <string>
#include <vector>

namespace golden {

class Package {
public:
    enum class Access { kRead, kWrite };

    // Opening for writing makes the file when there is none.
    Package(const std::string &path, Access access) : mFile(new cGZDBSegmentPackedFile)
    {
        mFile->AddRef();
        mOpen = Segment().Init() && Segment().SetPath(cRZString(path.c_str())) &&
                Segment().Open(true, access == Access::kWrite) != 0;
    }
    ~Package()
    {
        if (mOpen) Segment().Close();
        mFile->Release();
    }
    Package(const Package &) = delete;
    Package &operator=(const Package &) = delete;

    bool IsOpen() const { return mOpen; }
    // The file as every database segment, and as a packed file.
    cIGZPersistDBSegment &Segment() const { return *mFile; }
    cGZDBSegmentPackedFile &File() const { return *mFile; }

    bool Write(const cGZPersistResourceKey &key, const std::vector<uint8_t> &data) const
    {
        return Segment().WriteRecord(key, data.data(), static_cast<uint32_t>(data.size()));
    }
    // The record's bytes; none when there is no such record.
    std::vector<uint8_t> Read(const cGZPersistResourceKey &key) const
    {
        uint32_t size = Segment().GetRecordSize(key);
        if (size == 0 || size == kNoRecord) return {};
        std::vector<uint8_t> data(size);
        Segment().ReadRecord(key, data.data(), &size);
        data.resize(size);
        return data;
    }

    static constexpr uint32_t kNoRecord = 0xffffffffu; // GetRecordSize's answer

private:
    cGZDBSegmentPackedFile *mFile;
    bool mOpen = false;
};

} // namespace golden
