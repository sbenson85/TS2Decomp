#pragma once
// Reads back a file the code under test writes, through one handle that stays open over the test's cases.
//
// The first open for reading after a file has changed costs about 10 ms here (the virus scanner reads the file first),
// the read itself microseconds, so a test that writes and re-opens its file in every case spends its time in those opens. A
// handle opened earlier sees the same bytes: the file system keeps one view of a file for all its handles.
//
// Only for a file the code opens with shared access (the C runtime's fopen, std::ofstream): an exclusive open would fail
// while this handle lives. The handle shares everything, deletion included.
#include <windows.h>

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

class KeptFile {
public:
    explicit KeptFile(std::wstring path) : mPath(std::move(path)) {}
    ~KeptFile() { Close(); }
    KeptFile(const KeptFile &) = delete;
    KeptFile &operator=(const KeptFile &) = delete;

    // Opens the file now (Bytes() does when it has to). False when there is none.
    bool Open()
    {
        BY_HANDLE_FILE_INFORMATION info;
        if (mHandle != INVALID_HANDLE_VALUE && GetFileInformationByHandle(mHandle, &info) && info.nNumberOfLinks) return true;
        Close(); // deleted since: the path may name another file by now
        mHandle = CreateFileW(mPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                              OPEN_EXISTING, 0, nullptr);
        return mHandle != INVALID_HANDLE_VALUE;
    }

    // The whole file as it is now; empty when there is none.
    template <class Byte> std::vector<Byte> Bytes()
    {
        static_assert(sizeof(Byte) == 1);
        std::vector<Byte> out;
        if (!Open()) return out;
        out.resize(GetFileSize(mHandle, nullptr));
        DWORD read = 0;
        SetFilePointer(mHandle, 0, nullptr, FILE_BEGIN);
        if (!out.empty() && !ReadFile(mHandle, out.data(), static_cast<DWORD>(out.size()), &read, nullptr)) read = 0;
        out.resize(read);
        return out;
    }

private:
    void Close()
    {
        if (mHandle != INVALID_HANDLE_VALUE) CloseHandle(mHandle);
        mHandle = INVALID_HANDLE_VALUE;
    }

    std::wstring mPath;
    HANDLE mHandle = INVALID_HANDLE_VALUE;
};
