// cRZIniFile's writer, slot 10 SetString (0x9c6bbc). See cRZIniFile.h for the layout and
// cRZIniFileTables.h for the tables; the reader is cRZIniFileRead.size.cpp, the loader cRZIniFileLoad.size.cpp.
#include "rz/cRZIniFile.h"

#include "rz/StringKeyParser.h" // rzstring::LowerCase
#include "rz/cRZIniFileTables.h"

#include <cstdlib>
#include <utility>

namespace {

using rzini::IniKey;
using rzini::SecondTable;
using rzini::SectionTable;

constexpr char kLineEnd[] = "\r\n";
constexpr char kSectionFormat[] = "[%s]%s";
constexpr char kKeyFormat[] = "%s = %s%s";

const cRZString &AsRZ(const cIGZString &s)
{
    return static_cast<const cRZString &>(s);
}

void WriteText(cIGZFile *file, const cRZString &text)
{
    file->Write(text.mString.data(), static_cast<uint32_t>(text.mString.size()));
}

// "key = value" and its line end, at the file's position.
void WriteKeyLine(cIGZFile *file, const cIGZString &key, const cIGZString &value)
{
    cRZString line;
    line.Sprintf(kKeyFormat, AsRZ(key).ToChar(), AsRZ(value).ToChar(), kLineEnd);
    WriteText(file, line);
}

// The rest of the file from `from` read into memory, the key line written at `at`, the rest after it, and the file
// cut where that ends. A failed read changes nothing. Either way the caller clears mLoaded: the index is stale.
void RewriteFrom(cIGZFile *file, uint32_t from, int32_t at, bool seekFirst, const cIGZString &key, const cIGZString &value)
{
    const uint32_t count = file->Length() - from;
    void *rest = std::malloc(count);
    if (seekFirst) file->SeekToPosition(at);
    if (file->Read(rest, count)) {
        file->SeekToPosition(at);
        WriteKeyLine(file, key, value);
        file->Write(rest, count);
        file->SetLength(static_cast<uint32_t>(file->Position()));
    }
    std::free(rest);
}

} // namespace

// 0x9c6bbc. The section and key are written as given, the lookups are lowercased. A new file or section is not
// indexed for a new file (mLoaded cleared), and indexed at its header for a new section; a rewrite in the middle
// of the file clears mLoaded so the next read indexes again.
bool cRZIniFile::SetString(const cIGZString &section, const cIGZString &key, const cIGZString &value)
{
    if (AsRZ(section).mString.empty() || AsRZ(key).mString.empty()) return false;
    const bool havePath = !mPath.mString.empty();
    if (havePath) mFile->SetPath(mPath);

    if (havePath && !mFile->Exists()) {
        // A new file: the section header and the line.
        mLoaded = false;
        if (mFile->IsOpen()) mFile->Close();
        if (!Open(true)) return false;
        cRZString header;
        header.Sprintf(kSectionFormat, AsRZ(section).ToChar(), kLineEnd);
        WriteText(mFile, header);
        WriteKeyLine(mFile, key, value);
        ClearIfDisabled();
        return true;
    }

    if (!mLoaded && !Load(true)) return false;
    if (!mOpenForWrite && mFile->IsOpen()) mFile->Close();
    if (!mFile->IsOpen() && !Open(true)) return false;

    cRZString sectionLower(AsRZ(section), 0, 0xffffffff);
    rzstring::LowerCase(sectionLower);

    bool result = true;
    SectionTable &sections = mSections;
    auto found = sections.find(IniKey(sectionLower));
    if (found == sections.end()) {
        // A new section at the end of the file, after a blank line.
        mFile->SeekToEnd();
        cRZString text;
        bool endsWithBreak = false;
        if (mFile->Position() != 0) {
            char last = 0;
            mFile->SeekToRelativePosition(-1);
            endsWithBreak = mFile->Read(&last, 1) && (last == '\r' || last == '\n');
        }
        if (endsWithBreak)
            text.Sprintf("%s", kLineEnd);
        else
            text.Sprintf("%s%s", kLineEnd, kLineEnd);
        WriteText(mFile, text);
        const uint32_t headerAt = static_cast<uint32_t>(mFile->Position());
        text.Sprintf(kSectionFormat, AsRZ(section).ToChar(), kLineEnd);
        WriteText(mFile, text);
        WriteKeyLine(mFile, key, value);
        {
            std::pair<IniKey, uint32_t> entry{IniKey(sectionLower), headerAt};
            sections.insert(entry);
        }
        {
            std::pair<IniKey, IniKey> entry{IniKey(sectionLower), IniKey(AsRZ(section))};
            mNames.insert(entry);
        }
        ClearIfDisabled();
    } else if (static_cast<uint32_t>(mFile->SeekToPosition(static_cast<int32_t>(found->second))) >= mFile->Length()) {
        ClearIfDisabled();
        result = false;
    } else {
        cRZString lineKey;
        cRZString keyLower(AsRZ(key), 0, 0xffffffff);
        cRZString line;
        rzstring::LowerCase(keyLower);
        auto readLine = [this, &line] { return ReadLine(line.AsInterface()); };
        if (!readLine()) { // the section's own header line
            ClearIfDisabled();
            result = false;
        } else {
            int32_t lineAt = mFile->Position();
            bool placed = false;
            while (!placed && readLine()) {
                rzini::TrimLeading(line);
                if (!line.mString.empty() && line.mString[0] != ';') {
                    if (line.mString[0] == '[') {
                        // The next section: the line goes before it.
                        RewriteFrom(mFile, static_cast<uint32_t>(lineAt), lineAt, true, key, value);
                        mLoaded = false;
                        placed = true;
                        break;
                    }
                    cRZString prefix;
                    rzini::SplitOff(line, "=", prefix);
                    lineKey.mString = prefix.mString;
                    rzini::TrimTrailing(lineKey);
                    rzstring::LowerCase(lineKey);
                    if (lineKey.mString == keyLower.mString) {
                        // The key's line: replaced (with the blank lines after it).
                        RewriteFrom(mFile, static_cast<uint32_t>(mFile->Position()), lineAt, false, key, value);
                        mLoaded = false;
                        placed = true;
                        break;
                    }
                }
                lineAt = mFile->Position();
            }
            if (!placed) {
                // The section is the last one: the line goes at the end of the file.
                mFile->SeekToEnd();
                WriteKeyLine(mFile, key, value);
            }
            ClearIfDisabled();
        }
    }
    return result;
}
