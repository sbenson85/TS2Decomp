// cFreshScore (lane 261223r): see audio/cFreshScore.h.
#include "audio/cFreshScore.h"

#include "gz/cIGZFile.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "rz/cRZString.h"

#include <cstdio>
#include <memory>
#include <vector>

namespace {

constexpr char kVersionTag[] = "version";
constexpr uint32_t kOldestVersion = 5, kNewestVersion = 7; // 7 added the last flag of a cell
constexpr char kNoCell[] = "NONE";                         // the name of an empty place, in any case

// The text up to `delimiter`, cut off `text` with it; empty when there is none (and `text` stays).
void CutPart(cRZString &text, const char *delimiter, cRZString &part)
{
    cRZString cut;
    rzini::SplitOff(text, delimiter, cut);
    part.mString = cut.mString;
}
void CutLine(cRZString &text, cRZString &line) { CutPart(text, "\n", line); }

// The text of an open file, which is closed; false for an empty one.
bool ReadAll(cIGZFile &file, cRZString &text)
{
    const uint32_t length = file.Length();
    if (length == 0) return false;
    std::vector<char> buffer(length + 1); // the last one stays 0
    file.Read(buffer.data(), length);
    file.Close();
    text.FromChar(buffer.data());
    return true;
}

// A cell's line: 17 numbers (18 since version 7), the sound's name, then the cells it does not start with, "(column,row)"
// each. Null for an empty place.
std::unique_ptr<cFreshCell> ReadCell(cRZString &line, uint32_t version)
{
    auto cell = std::make_unique<cFreshCell>();
    int randomVolume = 0, randomPosition = 0, unidentified50 = 0, looping = 0, unidentified2c = 0, unidentified6c = 0;
    char name[0x104] = {};
    // DEVIATION(ub-fix): 0xb0e9d2 / 0xb0edb8 read the name without a limit into this buffer.
    if (version == kNewestVersion) {
        std::sscanf(line.ToChar(), "\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%259s",
                    &cell->mVolume, &randomVolume, &cell->mPositionX, &cell->mPositionZ, &randomPosition, &cell->mFadeInTime,
                    &cell->mFadeOutTime, &cell->mUnidentified48, &unidentified50, &cell->mLoopBeats, &looping,
                    &cell->mUnidentified58, &cell->mChance, &cell->mMinSemitones, &cell->mMaxSemitones, &unidentified2c,
                    &cell->mGroup, &unidentified6c, name);
    } else {
        std::sscanf(line.ToChar(), "\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%259s",
                    &cell->mVolume, &randomVolume, &cell->mPositionX, &cell->mPositionZ, &randomPosition, &cell->mFadeInTime,
                    &cell->mFadeOutTime, &cell->mUnidentified48, &unidentified50, &cell->mLoopBeats, &looping,
                    &cell->mUnidentified58, &cell->mChance, &cell->mMinSemitones, &cell->mMaxSemitones, &unidentified2c,
                    &cell->mGroup, name);
    }
    cell->mRandomVolume = randomVolume != 0;
    cell->mRandomPosition = randomPosition != 0;
    cell->mUnidentified50 = unidentified50 != 0;
    cell->mLooping = looping != 0;
    cell->mUnidentified2c = unidentified2c != 0;
    cell->mUnidentified6c = unidentified6c != 0;

    // ORIGINAL-BUG: 0xb0ea48 stops at the first "(" with nothing in front of it, so of "(1,2)(3,4)" only the first is read.
    cRZString skipped, place;
    for (CutPart(line, "(", skipped); !skipped.IsEmpty(); CutPart(line, "(", skipped)) {
        CutPart(line, ")", place);
        int column = 0, row = 0;
        std::sscanf(place.ToChar(), "%d,%d", &column, &row);
        cell->mConflicts.emplace_back(column, row);
    }

    cell->mName.mString = name;
    cRZString upperName(name);
    rzstring::UpperCase(upperName);
    if (upperName.mString == kNoCell) return nullptr;
    return cell;
}

} // namespace

cFreshScore::cFreshScore() {}

cIGZUnknown *__cdecl cFreshScore::Create() { return new cFreshScore; }

cFreshScore::~cFreshScore()
{
    for (auto &row : mCells)
        for (cFreshCell *&cell : row) {
            delete cell;
            cell = nullptr;
        }
}

bool cFreshScore::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cFreshScore::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

cFreshCell *cFreshScore::GetCell(int32_t row, int32_t column, uint32_t) { return mCells[row][column]; }

bool cFreshScore::Load(cIGZFile *file)
{
    cRZString text;
    return ReadAll(*file, text) && Parse(text);
}

bool cFreshScore::LoadFile(cRZString path)
{
    cRZString text;
    cRZFile file(path);
    return file.Open(1, 2, 1) && ReadAll(file, text) && Parse(text);
}

bool cFreshScore::Parse(cRZString &text)
{
    if (!text.StartsWith(kVersionTag, sizeof kVersionTag - 1, true)) return true;
    cRZString line;
    CutPart(text, kVersionTag, line);
    CutLine(text, line);
    const uint32_t version = StringKeyParser::ParseNumber(line.ToChar());
    if (version < kOldestVersion || version > kNewestVersion) return true;

    CutLine(text, line);
    CutLine(text, line);
    ReadSettings(line);
    CutLine(text, line);
    for (int32_t row = 0; row < mRows; ++row)
        for (int32_t column = 0; column < mColumns; ++column) {
            CutLine(text, line);
            mCells[row][column] = ReadCell(line, version).release();
        }
    return true;
}

void cFreshScore::ReadSettings(const cRZString &line)
{
    std::sscanf(line.ToChar(), "\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", &mVolume, &mWholeWindows,
                &mIntensityVoices, &mMaxVoices, &mRows, &mColumns, &mTempo, &mBeatsPerBar, &mColumnRadius, &mRowRadius,
                &mUnidentified38, &mUnidentified3c, &mColumnVoices, &mRowVoices);
}
