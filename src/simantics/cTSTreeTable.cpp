#include "simantics/cTSTreeTable.h"

#include "game/vtable.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistDBRecord.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSPersistSystem.h"

#pragma comment(linker, "/alternatename:_ts2_cTSTreeTable_vftable=??_7cTSTreeTable@@6BcITSTreeTable@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSTreeTable_resource_vftable=??_7cTSTreeTable@@6BcIGZPersistResource@@@")

namespace {

constexpr uint32_t kIStreamId = 0x051b11bd;      // cIGZIStream: a record's read face
constexpr uint32_t kOStreamId = 0xc51b11cb;      // cIGZOStream: a record's write face
constexpr uint32_t kFileRefClass = 0x0b54e37d;   // cTSObjectFileRef
constexpr uint32_t kStringSetClass = 0xdb4cb0f9; // cTSStringSet
constexpr uint32_t kActionTreeType = 0x42484156; // 'BHAV'
constexpr uint32_t kOpenForUpdate = 0, kOpenForRead = 4; // cITSObjectFileRef::Open's modes
constexpr int32_t kDefaultLanguage = 0, kCurrentLanguage = -1;

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// A row's name and comment are the string set's string `index + 1`.
uint32_t StringNumber(cITSTreeTableEntry &entry)
{
    return entry.GetIndex() + 1;
}

} // namespace

// 0x430c40
cTSTreeTable::cTSTreeTable(uint32_t unidentified10)
    : mRefCount(0), mUnidentified0c(false), mUnidentified10(unidentified10), mKey{kClassId, 0, 0, 0}
{
}

// The deleting destructor is slot 26 (0x431220): the file reference, the name, then the rows.
cTSTreeTable::~cTSTreeTable() noexcept(false) = default;

// 0x432820
cTSTreeTable *cTSTreeTable::Create()
{
    return new cTSTreeTable(0);
}

// 0x4339f0
bool cTSTreeTable::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:
    case kInterfaceId:
    case kSerializableId: *out = static_cast<cITSTreeTable *>(this); break;
    case kResourceId: *out = static_cast<cIGZPersistResource *>(this); break;
    default: return false;
    }
    AddRef();
    return true;
}

uint32_t cTSTreeTable::AddRef()
{
    return ++mRefCount;
}

// 0x4343e0
uint32_t cTSTreeTable::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// 0x4356d0: the marker (two -1 shorts, where older files had the row count and the version), the version and an unused
// word, the rows, the name. The version also goes on the stream as its metadata, which the rows read.
bool cTSTreeTable::Write(ifaces::cIGZOStream *target)
{
    cIGZOStream *const stream = As<cIGZOStream>(target);
    stream->SetSint16(-1);
    stream->SetSint16(-1);
    stream->SetUint32(kFileVersion);
    stream->SetUint32(0);
    stream->SetOwner(new cRZVariant(kFileVersion));
    const int16_t count = static_cast<int16_t>(mEntries.size());
    stream->SetSint16(count);
    for (int16_t i = 0; i < count; ++i) mEntries[i]->Write(target);
    stream->SetGZStr(&mName);
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

// 0x433b10
bool cTSTreeTable::Read(ifaces::cIGZIStream *source)
{
    constexpr uint32_t kNamedVersion = 0x47;       // from here on the file ends with the table's name
    constexpr int16_t kOldestVersion = 8;          // of the files without the marker
    cIGZIStream *const stream = As<cIGZIStream>(source);
    int16_t count = 0;
    int16_t oldVersion = 0;
    stream->GetSint16(&count);
    stream->GetSint16(&oldVersion);
    if (count == -1 && oldVersion == -1) {
        uint32_t version = 0;
        uint32_t unused = 0;
        stream->GetUint32(&version);
        stream->GetUint32(&unused);
        stream->SetOwner(new cRZVariant(version));
        stream->GetSint16(&count);
        ReadEntries(source, count);
        if (version >= kNamedVersion) {
            cRZString name;
            stream->GetGZStr(&name);
            mName.mString = name.mString;
        }
    } else {
        if (oldVersion < kOldestVersion) return false;
        uint8_t unused = 0;
        if (oldVersion > kOldestVersion) stream->GetUint8(&unused);
        stream->SetOwner(new cRZVariant(static_cast<uint32_t>(oldVersion)));
        ReadEntries(source, count);
    }
    return static_cast<uint8_t>(stream->GetError()) == 0;
}

void cTSTreeTable::ReadEntries(ifaces::cIGZIStream *stream, int16_t count)
{
    for (int16_t i = 0; i < count; ++i) {
        mEntries.emplace_back(new cTSTreeTableEntry);
        mEntries.back()->Read(stream);
    }
}

// 0x4328c0
uint32_t cTSTreeTable::GetGZCLSID()
{
    return kClassId;
}

// 0x433680: the key's fourth word, the name and the rows are kept.
bool cTSTreeTable::Init(uint32_t unidentified10)
{
    mUnidentified10 = unidentified10;
    mFile = nullptr;
    mKey.type = kClassId;
    mKey.group = 0;
    mKey.instance = 0;
    mUnidentified0c = false;
    return true;
}

// 0x433080
uint32_t cTSTreeTable::GetTableId()
{
    return GetInstance();
}

uint32_t cTSTreeTable::GetUnidentified10()
{
    return mUnidentified10;
}

uint32_t cTSTreeTable::GetCount()
{
    return static_cast<uint32_t>(mEntries.size());
}

bool cTSTreeTable::GetUnidentified0c()
{
    return mUnidentified0c;
}

void cTSTreeTable::SetUnidentified0c(bool value)
{
    mUnidentified0c = value;
}

// 0x433100
cITSTreeTableEntry *cTSTreeTable::GetEntry(int32_t position)
{
    if (position < 0 || static_cast<uint32_t>(position) >= mEntries.size()) return nullptr;
    return mEntries[position].Get();
}

// 0x432e60
cITSTreeTableEntry *cTSTreeTable::FindEntryByIndex(uint32_t index)
{
    for (const auto &entry : mEntries) {
        if (entry && entry->GetIndex() == index) return entry.Get();
    }
    return nullptr;
}

// 0x432ea0
cITSTreeTableEntry *cTSTreeTable::FindEntryByTrees(int16_t checkTreeId, int16_t actionTreeId)
{
    for (const auto &entry : mEntries) {
        if (entry && static_cast<int16_t>(entry->GetCheckTreeId()) == checkTreeId &&
            static_cast<int16_t>(entry->GetActionTreeId()) == actionTreeId)
            return entry.Get();
    }
    return nullptr;
}

// 0x431410: a new last row with the next free index; 0 when the table already has a row with these trees.
uint32_t cTSTreeTable::AddEntry(uint16_t checkTreeId, uint16_t actionTreeId)
{
    if (FindEntryByTrees(checkTreeId, actionTreeId)) return 0;
    const cRZAutoRefCount<cITSTreeTableEntry> added(new cTSTreeTableEntry);
    mEntries.push_back(added);
    added->SetCheckTreeId(checkTreeId);
    added->SetActionTreeId(actionTreeId);
    int32_t index = 0;
    for (size_t i = 0; i + 1 < mEntries.size(); ++i) {
        if (static_cast<int32_t>(mEntries[i]->GetIndex()) >= index) index = mEntries[i]->GetIndex() + 1;
    }
    added->SetIndex(index);
    return 1;
}

// 0x434420
uint32_t cTSTreeTable::RemoveEntry(cITSTreeTableEntry *entry)
{
    if (!entry) return 0;
    for (auto it = mEntries.begin(); it != mEntries.end(); ++it) {
        if (it->Get() != entry) continue;
        entry->ClearUses();
        mEntries.erase(it);
        return 1;
    }
    return 0;
}

// 0x431560
void cTSTreeTable::UnloadTrees()
{
    for (const auto &entry : mEntries) {
        if (entry) entry->ClearUses();
    }
}

// 0x431fd0: the table as tab-separated text, a heading row and then the rows' own text; `row` is the number of the first
// line of the output.
uint32_t cTSTreeTable::DumpText(cIGZOStream *stream, uint32_t row)
{
    stream->SetRZCharStr("\nTable Name\t");
    stream->SetGZStr(&mName);
    stream->SetRZCharStr("\n");
    row += 2;
    for (const auto &entry : mEntries) row = entry->DumpText(stream, row);
    stream->SetRZCharStr("\n");
    return row + 1;
}

bool cTSTreeTable::GetName(cIGZString *out)
{
    out->Copy(mName);
    return true;
}

// 0x435370
void cTSTreeTable::SetName(const cIGZString &name)
{
    mName.Copy(name);
}

// 0x434520: the table from its record (a fixed-size name, then Read's format), then the rows' names from the string set
// beside it. Always true, whatever the record held. (The original also reads each row's comment, into a string it never
// uses.)
bool cTSTreeTable::ReadFrom(cIGZPersistDBRecord *record)
{
    mKey = record->GetKey();
    if (!mFile) {
        GZCOM()->GetClassObject(kFileRefClass, cITSObjectFileRef::kIid, mFile.AsPPVoid());
        mFile->Open(mKey.group, kOpenForRead);
    }
    {
        // Zeroed, with room for the terminator, where the original has undefined behaviour (docs/lane/write.md): its buffer is
        // 0x40 uncleared bytes, scanned for a terminator (0x4345e0) even when the name fills them or no stream was there.
        char name[kRecordNameSize + 1] = {};
        cRZAutoRefCount<cIGZIStream> stream;
        if (record->QueryInterface(kIStreamId, stream.AsPPVoid())) stream->GetVoid(name, kRecordNameSize);
        mName = name;
    }
    mEntries.clear();
    cRZAutoRefCount<cIGZIStream> stream;
    if (record->QueryInterface(kIStreamId, stream.AsPPVoid())) Read(As<ifaces::cIGZIStream>(stream.Get()));

    StringSetRef names;
    if (FindNames(*mFile.Get(), mKey.instance, names)) {
        names->SetShowSource(TSGlobals()->TextDebuggingEnabled());
        cRZString name;
        for (const auto &entry : mEntries) {
            names->GetStringInto(&name, StringNumber(*entry.Get()), kCurrentLanguage);
            if (name.IsEmpty())
                NameAfterActionTree(*entry.Get());
            else
                entry->SetName(name);
        }
    }
    return true;
}

void cTSTreeTable::NameAfterActionTree(cITSTreeTableEntry &entry)
{
    cRZString name;
    cRZAutoRefCount<cITSPersistDBRecord> tree;
    if (mFile->OpenRecord(kActionTreeType, entry.GetActionTreeId(), tree.AsOut())) mFile->GetRecordName(tree.Get(), &name);
    if (name.IsEmpty()) {
        cRZString number;
        number.Sprintf("%d", static_cast<int16_t>(entry.GetActionTreeId()));
        name.Append("?");
        name.Append(number);
    }
    entry.SetName(name);
}

// The string set of the rows' names in the group of `file`.
bool cTSTreeTable::FindNames(cITSObjectFileRef &file, uint32_t instance, StringSetRef &names)
{
    const cGZPersistResourceKey key{kNamesType, file.GetGroup(), instance, 0};
    return static_cast<uint8_t>(PersistSystem()->GetResource(&key.type, cITSStringSet::kIid, names.AsPPVoid(), 0, 0)) != 0;
}

// 0x434ab0: the record ReadFrom reads, then the rows' names when the record's group can be opened for writing. False only
// when the record has no write stream.
bool cTSTreeTable::WriteTo(cIGZPersistDBRecord *record)
{
    cRZAutoRefCount<cIGZOStream> stream;
    if (!record->QueryInterface(kOStreamId, stream.AsPPVoid())) return false;
    // ORIGINAL-BUG: 0x434ab0 a name longer than the 0x40 bytes set aside is written in full, so the rows start later than
    // ReadFrom looks for them and the record cannot be read back.
    stream->SetVoid(mName.ToChar(), mName.Strlen());
    for (uint32_t length = mName.Strlen(); length < kRecordNameSize; ++length) stream->SetUint8(0);
    Write(As<ifaces::cIGZOStream>(stream.Get()));

    const cGZPersistResourceKey key = record->GetKey();
    cRZAutoRefCount<cITSObjectFileRef> file;
    GZCOM()->GetClassObject(kFileRefClass, cITSObjectFileRef::kIid, file.AsPPVoid());
    if (file->Open(key.group, kOpenForUpdate) == 0) SaveNames(*file.Get(), key.instance);
    return true;
}

// 0x431590: the rows' names into the string set `instance` of the file's group, then every string no row uses blanked. The
// set to blank is looked up by the table's own instance, not by `instance`. False when it cannot be stored or found.
bool cTSTreeTable::SaveNames(cITSObjectFileRef &file, uint32_t instance)
{
    if (!StoreEntryNames(file, instance)) return false;
    StringSetRef names;
    if (!FindNames(file, mKey.instance, names)) return false;
    bool blanked = false;
    for (int32_t i = 0; i < static_cast<int32_t>(names->GetStringCount(kDefaultLanguage)); ++i) {
        bool used = false;
        for (const auto &entry : mEntries) {
            if (entry->GetIndex() == static_cast<uint32_t>(i)) {
                used = true;
                break;
            }
        }
        if (used) continue;
        const cRZString empty;
        names->SetString(&empty, i + 1, kCurrentLanguage);
        names->SetComment(&empty, i + 1, kCurrentLanguage);
        blanked = true;
    }
    return blanked ? StoreEntryNames(file, instance) : true;
}

// 0x434c40: each row's name into its string of the set (a new set when there is none), the set lengthened with empty strings
// as needed; the comment of a debug-only row's string is marked with "!". True when the set was saved.
bool cTSTreeTable::StoreEntryNames(cITSObjectFileRef &file, uint32_t instance)
{
    // ORIGINAL-BUG: 0x434c40 the instance is cut to 16 bits with its sign here, where ReadFrom's and SaveNames's lookups of the
    // same set use all 32: a table whose instance does not fit in an int16_t saves its names under another instance.
    const cGZPersistResourceKey key{kNamesType, file.GetGroup(), static_cast<uint32_t>(static_cast<int16_t>(instance)), 0};
    StringSetRef names;
    if (!static_cast<uint8_t>(PersistSystem()->GetResource(&key.type, cITSStringSet::kIid, names.AsPPVoid(), 0, 0))) {
        GZCOM()->GetClassObject(kStringSetClass, cITSStringSet::kIid, names.AsPPVoid());
        names->GetPersistResource()->SetKey(key);
    }
    for (const auto &entry : mEntries) {
        const int32_t index = entry->GetIndex();
        while (static_cast<int32_t>(names->GetStringCount(kDefaultLanguage)) < index) {
            const cRZString empty;
            names->SetString(&empty, names->GetStringCount(kDefaultLanguage) + 1, kCurrentLanguage);
        }
        names->SetString(entry->GetNameString(), index + 1, kCurrentLanguage);

        cRZString comment;
        names->GetComment(&comment, index + 1, kCurrentLanguage);
        cRZString marked(comment.ToChar());
        // ORIGINAL-BUG: 0x434c40 the mark is put in front without looking for one already there, so every save of a
        // debug-only row makes its comment one "!" longer.
        if (entry->GetDebugOnly()) marked.mString = "!" + comment.mString;
        if (marked.mString != comment.mString) names->SetComment(&marked, index + 1, kCurrentLanguage);
    }
    return names->Commit() == 0;
}

cIGZPersistResource *cTSTreeTable::GetPersistResource()
{
    return this;
}

cITSTreeTable *cTSTreeTable::AsTreeTable()
{
    return this;
}

cITSTreeTable *cTSTreeTable::AsTreeTable2()
{
    return this;
}

// ---- the persist resource face (+4) ----

// 0x4330a0
cGZPersistResourceKey cTSTreeTable::GetKey()
{
    return mKey;
}

// 0x4352a0
bool cTSTreeTable::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSTreeTable::GetType()
{
    return mKey.type;
}

uint32_t cTSTreeTable::GetGroup()
{
    return mKey.group;
}

uint32_t cTSTreeTable::GetInstance()
{
    return mKey.instance;
}

bool cTSTreeTable::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSTreeTable::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSTreeTable::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSTreeTable::GetRefCount()
{
    return mRefCount;
}
