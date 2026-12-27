#include "ts/cTSFamilyHistory.h"

#include "game/game.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZVariant.h"
#include "rz/cRZVariant.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

// The version a stream was given through its metadata: slot 20's object, slot 78 of that returns a pointer to it.
uint32_t StreamVersion(ifaces::cIGZIStream *stream)
{
    auto *metadata = static_cast<ifaces::cIGZVariant *>(stream->GetMetadata());
    return *metadata->AsUint32Ref();
}

} // namespace

// ---- FamilyHistoryText ----

FamilyHistoryText::FamilyHistoryText(const cRZString &from)
{
    new (&value) cRZString(from);
}

FamilyHistoryText &FamilyHistoryText::operator=(const FamilyHistoryText &other)
{
    value.mString = other.value.mString;
    return *this;
}

FamilyHistoryText::~FamilyHistoryText()
{
    cRZString *str = &value;
    str->~cRZString();
}

// ---- FamilyHistoryEntry ----

FamilyHistoryEntry::FamilyHistoryEntry()
    : words{}, objectsValue(0), architectureValue(0), houseSquareFeet(0), houseSize(0), budgetValues{}, archSpend(0),
      funds(0), maxAspirationScore(0), minAspirationScore(0), agingTurnedOn(0), freeWillTurnedOn(0),
      onCommunityLot(0), padAfterFlags(0), texts(), friendCount(0), padEnd(0)
{
}

FamilyHistoryEntry::FamilyHistoryEntry(const FamilyHistoryEntry &other) : FamilyHistoryEntry()
{
    *this = other;
}

FamilyHistoryEntry &FamilyHistoryEntry::operator=(const FamilyHistoryEntry &other)
{
    for (int i = 0; i < 8; ++i) words[i] = other.words[i];
    objectsValue = other.objectsValue;
    architectureValue = other.architectureValue;
    houseSquareFeet = other.houseSquareFeet;
    houseSize = other.houseSize;
    for (int i = 0; i < 6; ++i) budgetValues[i] = other.budgetValues[i];
    archSpend = other.archSpend;
    funds = other.funds;
    friendCount = other.friendCount;
    maxAspirationScore = other.maxAspirationScore;
    minAspirationScore = other.minAspirationScore;
    agingTurnedOn = other.agingTurnedOn;
    freeWillTurnedOn = other.freeWillTurnedOn;
    onCommunityLot = other.onCommunityLot;
    if (&texts != &other.texts) texts.assign(other.texts.begin(), other.texts.end());
    return *this;
}

uint8_t FamilyHistoryEntry::Read(ifaces::cIGZIStream *stream)
{
    const uint32_t version = StreamVersion(stream);
    for (auto &word : words) stream->GetSint16(&word);
    // A failed 16-bit read leaves the scratch word as it was (a stack word in the original).
    int16_t scratch = 0;
    if (version < 0x29) {
        stream->GetSint16(&scratch);
        objectsValue = scratch;
        stream->GetSint16(&scratch);
        architectureValue = scratch;
    } else {
        stream->GetSint32(&objectsValue);
        stream->GetSint32(&architectureValue);
    }
    stream->GetSint16(&houseSquareFeet);
    stream->GetSint16(&houseSize);
    int16_t unused = 0; // five retired 16-bit fields
    for (int i = 0; i < 5; ++i) stream->GetSint16(&unused);
    if (version == 0) {
        for (auto &value : budgetValues) {
            stream->GetSint16(&scratch);
            value = scratch;
        }
    } else {
        for (auto &value : budgetValues) stream->GetSint32(&value);
    }
    stream->GetSint32(&archSpend);
    stream->GetSint32(&funds);
    stream->GetSint16(&friendCount);
    if (version > 0x4d) {
        stream->GetSint16(&maxAspirationScore);
        stream->GetSint16(&minAspirationScore);
        uint8_t a = 0, b = 0, c = 0;
        stream->GetUint8(&a);
        agingTurnedOn = a != 0;
        stream->GetUint8(&b);
        freeWillTurnedOn = b != 0;
        stream->GetUint8(&c);
        onCommunityLot = c != 0;
        texts.clear();
        uint32_t count = 0;
        stream->GetUint32(&count);
        for (uint32_t i = 0; i < count; ++i) {
            cRZString text;
            stream->GetGZStr(&text);
            texts.push_back(FamilyHistoryText(text));
        }
    }
    return stream->GetError() == 0;
}

uint8_t FamilyHistoryEntry::Write(ifaces::cIGZOStream *stream) const
{
    for (int16_t word : words) stream->SetSint16(word);
    stream->SetSint32(objectsValue);
    stream->SetSint32(architectureValue);
    stream->SetSint16(houseSquareFeet);
    stream->SetSint16(houseSize);
    for (int i = 0; i < 5; ++i) stream->SetSint16(0);
    for (int32_t value : budgetValues) stream->SetSint32(value);
    stream->SetSint32(archSpend);
    stream->SetSint32(funds);
    stream->SetSint16(friendCount);
    stream->SetSint16(maxAspirationScore);
    stream->SetSint16(minAspirationScore);
    stream->SetUint8(uint8_t(agingTurnedOn != 0));
    stream->SetUint8(uint8_t(freeWillTurnedOn != 0));
    stream->SetUint8(uint8_t(onCommunityLot != 0));
    stream->SetUint32(uint32_t(texts.size()));
    for (const auto &text : texts) stream->SetGZStr(const_cast<cRZString *>(&text.value));
    return stream->GetError() == 0;
}

// ---- cTSFamilyHistory ----

FILE *(__cdecl *cTSFamilyHistory::sOpen)(const char *path, const char *mode) = &fopen;
int(__cdecl *cTSFamilyHistory::sPrint)(FILE *file, const char *format, ...) = &fprintf;
int(__cdecl *cTSFamilyHistory::sClose)(FILE *file) = &fclose;

cITSFamilyHistory *cTSFamilyHistory::Create() { return new (std::nothrow) cTSFamilyHistory; }

cTSFamilyHistory::~cTSFamilyHistory() {}

bool cTSFamilyHistory::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 0x7ab5bcbc:
    case 1:
    case 0xe4fda3d4:
        *out = static_cast<cITSFamilyHistory *>(this);
        AddRef();
        return true;
    case 0x456b8f1d:
        *out = static_cast<cIGZPersistResource *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cTSFamilyHistory::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

cGZPersistResourceKey cTSFamilyHistory::GetKey()
{
    cGZPersistResourceKey key;
    std::memcpy(&key, mRecordKey, sizeof(key));
    return key;
}

bool cTSFamilyHistory::SetKey(const cGZPersistResourceKey &key)
{
    std::memcpy(mRecordKey, &key, sizeof(mRecordKey));
    return true;
}

namespace {
// The header row's column titles (each printed with "%s\t"); "Cheats Used\t" ends the row as its own format string.
const char *const kColumnTitles[] = {
    "Lot#", "#Members", "#Adult Males", "#Adult Females", "#Kid Males", "#Kid Females", "#Workers", "#Objects",
    "Objects Value", "Architecture Value", "House Square Feet", "House Size", "$Income", "$Bills", "$Food", "$Maintenance",
    "$Objects", "$Misc", "$Arch", "$Funds", "#Friends", "Max Aspiration Score", "Min Aspiration Score", "Aging Turned On",
    "Free Will Turned On", "On Community Lot",
};
} // namespace

void cTSFamilyHistory::WriteText(cIGZString *path)
{
    FILE *file = sOpen(path->ToChar(), "w");
    if (!file) return;
    for (int row = -1; row < int(mEntries.size()); ++row) {
        if (row == -1) {
            for (const char *title : kColumnTitles) sPrint(file, "%s\t", title);
            sPrint(file, "Cheats Used\t");
        } else {
            const FamilyHistoryEntry &entry = mEntries[row];
            for (int16_t word : entry.words) sPrint(file, "%d\t", int(word));
            sPrint(file, "%d\t", entry.objectsValue);
            sPrint(file, "%d\t", entry.architectureValue);
            sPrint(file, "%d\t", int(entry.houseSquareFeet));
            sPrint(file, "%d\t", int(entry.houseSize));
            for (int32_t value : entry.budgetValues) sPrint(file, "%d\t", value);
            sPrint(file, "%d\t", entry.archSpend);
            sPrint(file, "%d\t", entry.funds);
            sPrint(file, "%d\t", int(entry.friendCount));
            sPrint(file, "%d\t", int(entry.maxAspirationScore));
            sPrint(file, "%d\t", int(entry.minAspirationScore));
            sPrint(file, "%d\t", unsigned(entry.agingTurnedOn));
            sPrint(file, "%d\t", unsigned(entry.freeWillTurnedOn));
            sPrint(file, "%d\t", unsigned(entry.onCommunityLot));
            std::string texts;
            for (const FamilyHistoryText &text : entry.texts) texts.append(text.value.mString + ". ");
            sPrint(file, "%s\t", texts.c_str());
        }
        sPrint(file, "\n");
    }
    sClose(file);
}

bool cTSFamilyHistory::Write(ifaces::cIGZOStream *stream)
{
    auto *metadata = new cRZVariant(uint32_t(kVersion));
    stream->SetMetadata(metadata);
    const uint32_t classId = GetGZCLSID();
    stream->SetUint32(classId);
    stream->SetUint32(kVersion);
    stream->SetUint32(0);
    stream->SetUint8(0);
    const uint32_t count = uint32_t(mEntries.size());
    stream->SetUint32(count);
    for (uint32_t i = 0; i < count; ++i) mEntries[i].Write(stream);
    return stream->GetError() == 0;
}

bool cTSFamilyHistory::Read(ifaces::cIGZIStream *stream)
{
    // Failed reads leave these as they were (stack words in the original): they start at zero.
    uint32_t classId = 0, version = 0, spare = 0, count = 0;
    uint8_t unusedFlag = 0;
    stream->GetUint32(&classId);
    stream->GetUint32(&version);
    stream->GetUint32(&spare);
    auto *metadata = new cRZVariant(uint32_t(version));
    stream->SetMetadata(metadata);
    stream->GetUint8(&unusedFlag);
    stream->GetUint32(&count);
    mEntries.clear();
    {
        const FamilyHistoryEntry blank;
        mEntries.insert(mEntries.begin(), count, blank);
    }
    for (uint32_t i = 0; i < count; ++i) mEntries[i].Read(stream);
    return stream->GetError() == 0;
}

uint32_t cTSFamilyHistory::GetGZCLSID()
{
    return kClassId;
}

void cTSFamilyHistory::AddEntry(const FamilyHistoryEntry &entry)
{
    while (mEntries.size() > kMaxEntries - 1) mEntries.erase(mEntries.begin());
    FamilyHistoryEntry copy(entry);
    mEntries.push_back(std::move(copy));
}

void cTSFamilyHistory::GetEntries(FamilyHistoryEntryServiceVector *out)
{
    for (const auto &entry : mEntries) {
        // ORIGINAL-BUG: the original copies each entry's texts into a temporary it never uses (an allocation and a
        // free through the allocator service per entry with texts).
        const FamilyHistoryTextVector unused(entry.texts);
        out->push_back(entry);
    }
}

// ---- adapters (the RVA hooks) ----

using Adapters = cTSFamilyHistoryAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, out);
}

uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}

bool __fastcall Adapters::Write(Self *self, void *, ifaces::cIGZOStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Write(stream);
}

bool __fastcall Adapters::Read(Self *self, void *, ifaces::cIGZIStream *stream)
{
    [[msvc::forceinline_calls]] return self->Self::Read(stream);
}

uint32_t __fastcall Adapters::GetGZCLSID(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::GetGZCLSID();
}

void __fastcall Adapters::AddEntry(Self *self, void *, const FamilyHistoryEntry &entry)
{
    [[msvc::forceinline_calls]] return self->Self::AddEntry(entry);
}

void __fastcall Adapters::GetEntries(Self *self, void *, FamilyHistoryEntryServiceVector *out)
{
    [[msvc::forceinline_calls]] return self->Self::GetEntries(out);
}

void __fastcall Adapters::WriteText(Self *self, void *, cIGZString *path)
{
    [[msvc::forceinline_calls]] return self->Self::WriteText(path);
}

// 0x49ba80: the scalar deleting destructor (the destructor is inline in the original too).
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
